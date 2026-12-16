// TP5 - Simplification de maillages  (HAI714I)
//
// Utilisation (depuis le dossier de build) :
//   ./tp                    interface interactive (Polyscope)
//   ./tp chemin/mesh.obj    interface interactive sur un maillage donne
//   ./tp --batch            genere les livrables dans ../results :
//                             - meshes/      maillages simplifies (.obj)
//                             - stats.csv / stats.tex  statistiques + temps

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "polyscope/polyscope.h"
#include "polyscope/surface_mesh.h"

#include <igl/point_mesh_squared_distance.h>

#include "edge_collapse.h"
#include "obj_reader.h"
#include "vertex_clustering.h"

namespace fs = std::filesystem;

// ============================================================================
// Donnees et utilitaires communs
// ============================================================================

namespace {

const std::vector<std::string> kMeshNames = {"bunny", "fandisk", "horse", "lucy", "roal"};
const std::vector<int> kResolutions = {8, 16, 32, 64, 128};

// Racine du projet : dossier contenant data/mesh (on lance depuis build/ ou depuis la racine).
fs::path findProjectRoot()
{
    for (fs::path p : {fs::path(".."), fs::path("."), fs::path("../..")})
        if (fs::exists(p / "data" / "mesh")) return fs::canonical(p);
    throw std::runtime_error("Dossier data/mesh introuvable (lancer depuis build/ ou la racine)");
}

struct Mesh {
    std::string name;
    std::vector<glm::vec3> points;
    std::vector<std::vector<int>> faces;
};

Mesh loadMesh(const fs::path& path)
{
    Mesh m;
    m.name = path.stem().string();
    readOBJ(path.string(), m.points, m.faces);
    return m;
}

// Exercice 1 : informations sur le maillage charge.
void printMeshInfo(const Mesh& m)
{
    glm::vec3 bmin, bmax;
    computeBoundingBox(m.points, bmin, bmax);
    const glm::vec3 L = bmax - bmin;
    std::cout << "Maillage '" << m.name << "'\n"
              << "  sommets : " << m.points.size() << "\n"
              << "  faces   : " << m.faces.size() << "\n"
              << "  bmin    : (" << bmin.x << ", " << bmin.y << ", " << bmin.z << ")\n"
              << "  bmax    : (" << bmax.x << ", " << bmax.y << ", " << bmax.z << ")\n"
              << "  dimensions : " << L.x << " x " << L.y << " x " << L.z << "\n";
}

// Couleur pseudo-aleatoire stable par identifiant de groupe (visualisation des cellules).
std::vector<glm::vec3> clusterColors(const std::vector<int>& vertexCluster)
{
    std::vector<glm::vec3> colors(vertexCluster.size());
    for (size_t i = 0; i < vertexCluster.size(); ++i) {
        unsigned h = static_cast<unsigned>(vertexCluster[i]) * 2654435761u;
        h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
        colors[i] = glm::vec3((h & 0xFF) / 255.f, ((h >> 8) & 0xFF) / 255.f, ((h >> 16) & 0xFF) / 255.f) * 0.8f + 0.2f;
    }
    return colors;
}

// Orientation de presentation de chaque maillage : axe vertical et direction de la camera.
struct ViewConfig {
    glm::vec3 up, front;
};

ViewConfig viewConfig(const std::string& name)
{
    if (name == "lucy") return {{0, 0, 1}, {0, 1, 0}};   // modele Z-up
    if (name == "horse") return {{0, 1, 0}, {1, 0, 0}};  // vu de profil
    return {{0, 1, 0}, {0, 0, 1}};
}

// Decalage du maillage simplifie pour l'afficher a droite de l'original.
glm::vec3 sideOffset(const std::string& name, const std::vector<glm::vec3>& points)
{
    const ViewConfig vc = viewConfig(name);
    const glm::vec3 right = glm::cross(-vc.front, vc.up);
    glm::vec3 bmin, bmax;
    computeBoundingBox(points, bmin, bmax);
    const float extent = std::abs(glm::dot(bmax - bmin, glm::abs(right)));
    return 1.2f * extent * right;
}

// ============================================================================
// Mode interactif (Exercices 1, 3 et 6)
// ============================================================================

struct AppState {
    fs::path root;
    Mesh input;
    int meshIndex = 0;
    int resolution = 32;
    int strategy = 0; // Representative
    bool autoUpdate = true;
    bool sideBySide = true;
    bool showClusterColors = true;
    float collapseRatio = 0.1f; // fraction de sommets conservee par Edge Collapse

    SimplificationResult last;
    std::string lastMethod;
    size_t simplifiedV = 0, simplifiedF = 0;
    double lastTimeMs = 0.0;
    std::vector<glm::vec3> currentPoints;
    std::vector<std::vector<int>> currentFaces;
} app;

void placeSimplified(polyscope::SurfaceMesh* sm)
{
    // setPosition (absolu) et non translate : la transformation est une valeur
    // persistante de Polyscope, conservee entre deux enregistrements du meme nom.
    sm->setPosition(app.sideBySide ? sideOffset(app.input.name, app.input.points) : glm::vec3(0.f));
    polyscope::updateStructureExtents();
}

void showSimplified(const std::vector<glm::vec3>& pts, const std::vector<std::vector<int>>& faces)
{
    app.currentPoints = pts;
    app.currentFaces = faces;
    removeUnreferencedVertices(app.currentPoints, app.currentFaces);
    app.simplifiedV = app.currentPoints.size();
    app.simplifiedF = app.currentFaces.size();
    auto* sm = polyscope::registerSurfaceMesh("simplified mesh", app.currentPoints, app.currentFaces);
    sm->setEdgeWidth(1.0);
    sm->setSurfaceColor(glm::vec3(0.95f, 0.55f, 0.2f));
    placeSimplified(sm);
}

void runClustering()
{
    const auto strategy = static_cast<Representative>(app.strategy);
    app.last = vertexClustering(app.input.points, app.input.faces, app.resolution, strategy);
    app.lastTimeMs = app.last.timeMs;
    app.lastMethod = std::string("Vertex Clustering (") + representativeName(strategy) + ")";

    // Exercice 3 : identifiant de groupe affiche comme quantite scalaire sur les sommets.
    auto* in = polyscope::getSurfaceMesh("input mesh");
    std::vector<double> ids(app.last.vertexCluster.begin(), app.last.vertexCluster.end());
    in->addVertexScalarQuantity("cluster id", ids);
    in->addVertexColorQuantity("cluster (couleurs)", clusterColors(app.last.vertexCluster))
            ->setEnabled(app.showClusterColors);

    showSimplified(app.last.simplifiedPoints, app.last.simplifiedFaces);
}

void runEdgeCollapse()
{
    const int target = std::max(4, static_cast<int>(app.collapseRatio * app.input.points.size()));
    EdgeCollapseResult r = edgeCollapse(app.input.points, app.input.faces, target);
    app.lastTimeMs = r.timeMs;
    app.lastMethod = "Edge Collapse (milieu de l'arete)";
    showSimplified(r.points, r.faces);
}

void loadAppMesh(const fs::path& path)
{
    app.input = loadMesh(path);
    printMeshInfo(app.input);
    polyscope::removeAllStructures();
    auto* in = polyscope::registerSurfaceMesh("input mesh", app.input.points, app.input.faces);
    in->setEdgeWidth(0.5);
    runClustering();
    polyscope::view::resetCameraToHomeView();
}

void callback()
{
    ImGui::PushItemWidth(160);
    ImGui::TextUnformatted("TP5 - Vertex Clustering");
    ImGui::Separator();

    // Choix du maillage
    std::vector<const char*> names;
    for (const auto& n : kMeshNames) names.push_back(n.c_str());
    if (ImGui::Combo("maillage", &app.meshIndex, names.data(), static_cast<int>(names.size())))
        loadAppMesh(app.root / "data" / "mesh" / (kMeshNames[app.meshIndex] + ".obj"));

    // Exercice 6 : resolution de la grille et relance de la simplification
    bool changed = ImGui::SliderInt("resolution R", &app.resolution, 2, 256);
    const char* strategies[] = {"barycentre", "QEM", "sommet le plus proche"};
    changed |= ImGui::Combo("representant", &app.strategy, strategies, 3);
    ImGui::Checkbox("mise a jour auto", &app.autoUpdate);
    if (ImGui::Button("Simplifier (Vertex Clustering)") || (changed && app.autoUpdate)) runClustering();

    if (ImGui::Checkbox("cote a cote", &app.sideBySide) && polyscope::hasSurfaceMesh("simplified mesh"))
        placeSimplified(polyscope::getSurfaceMesh("simplified mesh"));
    if (ImGui::Checkbox("couleurs des cellules", &app.showClusterColors) && polyscope::hasSurfaceMesh("input mesh")) {
        auto* q = polyscope::getSurfaceMesh("input mesh")->getQuantity("cluster (couleurs)");
        if (q) q->setEnabled(app.showClusterColors);
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Bonus : Edge Collapse");
    ImGui::SliderFloat("sommets conserves", &app.collapseRatio, 0.01f, 0.9f, "%.2f");
    if (ImGui::Button("Simplifier (Edge Collapse)")) runEdgeCollapse();

    // Statistiques (comparaison de complexite)
    ImGui::Separator();
    const double V0 = static_cast<double>(app.input.points.size());
    const double F0 = static_cast<double>(app.input.faces.size());
    ImGui::Text("%s", app.lastMethod.c_str());
    ImGui::Text("sommets : %zu -> %zu  (rho_V = %.1f %%)", app.input.points.size(), app.simplifiedV,
                100.0 * (1.0 - app.simplifiedV / V0));
    ImGui::Text("faces   : %zu -> %zu  (rho_F = %.1f %%)", app.input.faces.size(), app.simplifiedF,
                100.0 * (1.0 - app.simplifiedF / F0));
    ImGui::Text("temps   : %.2f ms", app.lastTimeMs);
    if (app.lastMethod.rfind("Vertex", 0) == 0) {
        ImGui::Text("taille de cellule h = %.5f", app.last.cellSize);
        ImGui::Text("faces degenerees supprimees : %d", app.last.degenerateRemoved);
        ImGui::Text("faces dupliquees supprimees : %d", app.last.duplicatesRemoved);
    }

    ImGui::Separator();
    if (ImGui::Button("Exporter le maillage simplifie (.obj)")) {
        const fs::path dir = app.root / "results" / "meshes";
        fs::create_directories(dir);
        const fs::path out = dir / (app.input.name + "_interactive.obj");
        writeOBJ(out.string(), app.currentPoints, app.currentFaces);
        std::cout << "Ecrit : " << out << "\n";
    }
    ImGui::PopItemWidth();
}

int runInteractive(const fs::path& root, const fs::path& meshPath)
{
    app.root = root;
    polyscope::options::autocenterStructures = false;
    polyscope::view::windowWidth = 1280;
    polyscope::view::windowHeight = 800;
    polyscope::init();

    const std::string stem = meshPath.stem().string();
    auto it = std::find(kMeshNames.begin(), kMeshNames.end(), stem);
    if (it != kMeshNames.end()) app.meshIndex = static_cast<int>(it - kMeshNames.begin());
    loadAppMesh(meshPath);

    polyscope::state::userCallback = callback;
    polyscope::show();
    return 0;
}


// Mode batch : generation des livrables 


struct GeomError {
    double rms = 0.0, max = 0.0; // en % de la diagonale de la boite englobante
};

// Erreur geometrique : distance de chaque sommet original a la surface simplifiee
// (approximation de la distance de Hausdorff unilaterale), via libigl (AABB).
GeomError surfaceError(const std::vector<glm::vec3>& original,
                       const std::vector<glm::vec3>& pts, const std::vector<std::vector<int>>& faces)
{
    GeomError e;
    if (faces.empty()) return e;
    Eigen::MatrixXd P(original.size(), 3), V(pts.size(), 3);
    Eigen::MatrixXi F(faces.size(), 3);
    for (size_t i = 0; i < original.size(); ++i) P.row(i) << original[i].x, original[i].y, original[i].z;
    for (size_t i = 0; i < pts.size(); ++i) V.row(i) << pts[i].x, pts[i].y, pts[i].z;
    for (size_t i = 0; i < faces.size(); ++i) F.row(i) << faces[i][0], faces[i][1], faces[i][2];
    Eigen::VectorXd sqrD;
    Eigen::VectorXi I;
    Eigen::MatrixXd C;
    igl::point_mesh_squared_distance(P, V, F, sqrD, I, C);
    glm::vec3 bmin, bmax;
    computeBoundingBox(original, bmin, bmax);
    const double diag = glm::length(bmax - bmin);
    e.rms = 100.0 * std::sqrt(sqrD.mean()) / diag;
    e.max = 100.0 * std::sqrt(sqrD.maxCoeff()) / diag;
    return e;
}

struct StatRow {
    std::string mesh, method;
    int resolution;
    size_t V0, F0, V1, F1;
    int degenerate, duplicates, components0, components1;
    double timeMs;
    GeomError err;
};

double medianTime(std::vector<double> t)
{
    std::sort(t.begin(), t.end());
    return t[t.size() / 2];
}

// Nombre decimal au format francais (virgule) pour LaTeX.
std::string texDecimal(double x, int precision)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(precision) << x;
    std::string str = s.str();
    std::replace(str.begin(), str.end(), '.', ',');
    return str;
}

// Entier avec separateur de milliers LaTeX (1\,436).
std::string texInteger(size_t n)
{
    std::string digits = std::to_string(n), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += "\\,";
        out += digits[i];
    }
    return out;
}

std::string texMethod(const std::string& method)
{
    if (method == "clustering-barycentre") return "Clustering (barycentre)";
    if (method == "clustering-qem") return "Clustering (QEM)";
    if (method == "edge-collapse") return "Edge Collapse";
    return method;
}

// Ecrit stats.csv (donnees brutes) et stats.tex (tableau LaTeX a inclure avec \input,
// necessite les paquets longtable et booktabs).
void writeStats(const fs::path& dir, const std::vector<StatRow>& rows)
{
    std::ofstream csv(dir / "stats.csv");
    csv << "mesh,method,R,V_initial,V_final,F_initial,F_final,rho_V,rho_F,"
           "degenerate_removed,duplicates_removed,components_initial,components_final,time_ms,"
           "error_rms_pct_diag,error_max_pct_diag\n";

    std::ofstream tex(dir / "stats.tex");
    tex << "% Genere automatiquement par ./tp --batch -- ne pas modifier a la main.\n"
           "% Necessite \\usepackage{longtable,booktabs}.\n"
           "{\\footnotesize\n"
           "\\setlength{\\tabcolsep}{2.5pt}\n"
           "\\begin{longtable}{lrrrrrrrcrrr}\n"
           "\\caption{Statistiques complètes de simplification (temps : médiane de plusieurs exécutions ; "
           "erreurs en \\% de la diagonale de la boîte englobante).}\\label{tab:stats}\\\\\n"
           "\\toprule\n"
           "Méthode & $R$ & $|V|$ & $|F|$ & $\\rho_V$ & $\\rho_F$ & Dég. & Doubl. & Comp. & Temps (ms) "
           "& RMS & Max \\\\\n"
           "\\midrule\n"
           "\\endfirsthead\n"
           "\\toprule\n"
           "Méthode & $R$ & $|V|$ & $|F|$ & $\\rho_V$ & $\\rho_F$ & Dég. & Doubl. & Comp. & Temps (ms) "
           "& RMS & Max \\\\\n"
           "\\midrule\n"
           "\\endhead\n"
           "\\bottomrule\n"
           "\\endlastfoot\n";

    std::string currentMesh;
    for (const auto& r : rows) {
        const double rv = 1.0 - static_cast<double>(r.V1) / r.V0;
        const double rf = 1.0 - static_cast<double>(r.F1) / r.F0;
        csv << r.mesh << ',' << r.method << ',' << r.resolution << ',' << r.V0 << ',' << r.V1 << ','
            << r.F0 << ',' << r.F1 << ',' << rv << ',' << rf << ',' << r.degenerate << ',' << r.duplicates
            << ',' << r.components0 << ',' << r.components1 << ',' << r.timeMs
            << ',' << r.err.rms << ',' << r.err.max << '\n';

        // Une ligne d'en-tete par maillage avec sa taille initiale.
        if (r.mesh != currentMesh) {
            if (!currentMesh.empty()) tex << "\\midrule\n";
            tex << "\\multicolumn{12}{l}{\\textbf{" << r.mesh << "} -- " << texInteger(r.V0) << " sommets, "
                << texInteger(r.F0) << " faces} \\\\\n";
            currentMesh = r.mesh;
        }
        tex << texMethod(r.method) << " & " << (r.resolution > 0 ? std::to_string(r.resolution) : "--")
            << " & " << texInteger(r.V1) << " & " << texInteger(r.F1)
            << " & " << texDecimal(100.0 * rv, 2) << "\\,\\% & " << texDecimal(100.0 * rf, 2) << "\\,\\%"
            << " & " << texInteger(r.degenerate) << " & " << texInteger(r.duplicates)
            << " & $" << r.components0 << "\\to" << r.components1 << "$"
            << " & " << texDecimal(r.timeMs, 2)
            << " & " << texDecimal(r.err.rms, 3) << " & " << texDecimal(r.err.max, 3) << " \\\\\n";
    }
    tex << "\\end{longtable}\n}\n";
}

int runBatch(const fs::path& root)
{
    const fs::path out = root / "results";
    const fs::path meshDir = out / "meshes";
    fs::create_directories(meshDir);

    std::vector<StatRow> rows;
    const std::vector<Representative> strategies = {Representative::Barycenter, Representative::QEM};

    for (const auto& name : kMeshNames) {
        const fs::path path = root / "data" / "mesh" / (name + ".obj");
        if (!fs::exists(path)) continue;
        Mesh m = loadMesh(path);
        printMeshInfo(m);
        const int comp0 = countConnectedComponents(static_cast<int>(m.points.size()), m.faces);
        const int runs = m.points.size() > 200000 ? 3 : 7; // mediane sur plusieurs executions

        for (Representative s : strategies) {
            for (int R : kResolutions) {
                std::vector<double> times;
                SimplificationResult r;
                for (int k = 0; k < runs; ++k) {
                    r = vertexClustering(m.points, m.faces, R, s);
                    times.push_back(r.timeMs);
                }
                std::vector<glm::vec3> pts = r.simplifiedPoints;
                std::vector<std::vector<int>> faces = r.simplifiedFaces;
                removeUnreferencedVertices(pts, faces);
                const int comp1 = countConnectedComponents(static_cast<int>(pts.size()), faces);

                const std::string tag = (s == Representative::Barycenter) ? "barycentre" : "qem";
                rows.push_back({m.name, std::string("clustering-") + tag, R, m.points.size(), m.faces.size(),
                                pts.size(), faces.size(), r.degenerateRemoved, r.duplicatesRemoved,
                                comp0, comp1, medianTime(times), surfaceError(m.points, pts, faces)});
                writeOBJ((meshDir / (m.name + "_R" + std::to_string(R) + "_" + tag + ".obj")).string(), pts, faces);
                std::cout << "  [" << tag << "] R=" << std::setw(3) << R << "  V=" << pts.size()
                          << "  F=" << faces.size() << "  t=" << medianTime(times) << " ms"
                          << "  err_rms=" << rows.back().err.rms << "%\n";
            }
        }

        // Bonus : Edge Collapse avec le meme nombre de sommets que le clustering R = 32.
        if (m.points.size() <= 60000) {
            const auto it = std::find_if(rows.begin(), rows.end(), [&](const StatRow& row) {
                return row.mesh == m.name && row.method == "clustering-barycentre" && row.resolution == 32;
            });
            const int target = static_cast<int>(it->V1);
            EdgeCollapseResult ec = edgeCollapse(m.points, m.faces, target);
            const int comp1 = countConnectedComponents(static_cast<int>(ec.points.size()), ec.faces);
            rows.push_back({m.name, "edge-collapse", 0, m.points.size(), m.faces.size(), ec.points.size(),
                            ec.faces.size(), 0, 0, comp0, comp1, ec.timeMs,
                            surfaceError(m.points, ec.points, ec.faces)});
            writeOBJ((meshDir / (m.name + "_edgecollapse_V" + std::to_string(ec.points.size()) + ".obj")).string(),
                     ec.points, ec.faces);
            std::cout << "  [edge collapse] V=" << ec.points.size() << "  F=" << ec.faces.size()
                      << "  contractions=" << ec.collapses << "  refusees=" << ec.rejectedCollapses
                      << "  t=" << ec.timeMs << " ms\n";
        }
    }

    writeStats(out, rows);
    std::cout << "\nLivrables ecrits dans " << out << "\n";
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    try {
        const fs::path root = findProjectRoot();
        std::vector<std::string> args(argv + 1, argv + argc);
        const bool batch = std::find(args.begin(), args.end(), "--batch") != args.end();
        if (batch) return runBatch(root);

        fs::path meshPath = root / "data" / "mesh" / "bunny.obj";
        for (const auto& a : args)
            if (a.rfind("--", 0) != 0) meshPath = a;
        return runInteractive(root, meshPath);
    } catch (const std::exception& e) {
        std::cerr << "Erreur : " << e.what() << "\n";
        return 1;
    }
}
