#include "vertex_clustering.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

#include <Eigen/Dense>

// ============================================================================
// Exercice 2 : boite englobante et grille
// ============================================================================

void computeBoundingBox(
        const std::vector<glm::vec3>& points,
        glm::vec3& bmin,
        glm::vec3& bmax)
{
    bmin = glm::vec3(std::numeric_limits<float>::max());
    bmax = glm::vec3(std::numeric_limits<float>::lowest());
    for (const glm::vec3& p : points) {
        bmin = glm::min(bmin, p);
        bmax = glm::max(bmax, p);
    }
}

float computeCellSize(const glm::vec3& bmin, const glm::vec3& bmax, int resolution)
{
    const glm::vec3 L = bmax - bmin;
    const float maxL = std::max({L.x, L.y, L.z});
    return maxL / static_cast<float>(std::max(resolution, 1));
}

glm::ivec3 getGridCoordinates(
        const glm::vec3& p,
        const glm::vec3& bmin,
        float cellSize)
{
    return glm::ivec3(
            static_cast<int>(std::floor((p.x - bmin.x) / cellSize)),
            static_cast<int>(std::floor((p.y - bmin.y) / cellSize)),
            static_cast<int>(std::floor((p.z - bmin.z) / cellSize)));
}

// ============================================================================
// Exercice 3 : affectation des sommets aux cellules
// ============================================================================

namespace {

// Les coordonnees de cellule sont >= 0 : on les empaquette sur 21 bits chacune
// dans un entier 64 bits, utilise comme cle de la table de hachage.
inline std::uint64_t packCell(const glm::ivec3& c)
{
    return (static_cast<std::uint64_t>(c.x) & 0x1FFFFF)
         | ((static_cast<std::uint64_t>(c.y) & 0x1FFFFF) << 21)
         | ((static_cast<std::uint64_t>(c.z) & 0x1FFFFF) << 42);
}

} // namespace

int assignVerticesToCells(
        const std::vector<glm::vec3>& points,
        const glm::vec3& bmin,
        float cellSize,
        std::vector<int>& vertexCluster)
{
    std::unordered_map<std::uint64_t, int> cellToCluster;
    cellToCluster.reserve(points.size());
    vertexCluster.assign(points.size(), -1);

    for (size_t i = 0; i < points.size(); ++i) {
        const glm::ivec3 g = getGridCoordinates(points[i], bmin, cellSize);
        // Un sommet situe exactement sur bmax tomberait dans la cellule R :
        // on garde la cle telle quelle, ce qui revient a une cellule de plus
        // sur le bord (sans consequence sur le resultat).
        auto [it, inserted] = cellToCluster.try_emplace(
                packCell(g), static_cast<int>(cellToCluster.size()));
        vertexCluster[i] = it->second;
    }
    return static_cast<int>(cellToCluster.size());
}

// ============================================================================
// Exercice 4 / 4.5 : sommets representatifs
// ============================================================================

const char* representativeName(Representative r)
{
    switch (r) {
        case Representative::Barycenter:    return "barycentre";
        case Representative::QEM:           return "QEM";
        case Representative::ClosestVertex: return "sommet le plus proche";
    }
    return "?";
}

namespace {

void computeBarycenters(
        const std::vector<glm::vec3>& points,
        const std::vector<int>& vertexCluster,
        int clusterCount,
        std::vector<glm::vec3>& out)
{
    // Accumulation de la somme des positions et du nombre de sommets par cellule.
    std::vector<glm::dvec3> sum(clusterCount, glm::dvec3(0.0));
    std::vector<int> count(clusterCount, 0);
    for (size_t i = 0; i < points.size(); ++i) {
        sum[vertexCluster[i]] += glm::dvec3(points[i]);
        count[vertexCluster[i]] += 1;
    }
    out.resize(clusterCount);
    for (int c = 0; c < clusterCount; ++c)
        out[c] = glm::vec3(sum[c] / static_cast<double>(std::max(count[c], 1)));
}

void computeClosestVertices(
        const std::vector<glm::vec3>& points,
        const std::vector<int>& vertexCluster,
        int clusterCount,
        std::vector<glm::vec3>& out)
{
    std::vector<glm::vec3> bary;
    computeBarycenters(points, vertexCluster, clusterCount, bary);
    std::vector<float> best(clusterCount, std::numeric_limits<float>::max());
    out = bary;
    for (size_t i = 0; i < points.size(); ++i) {
        const int c = vertexCluster[i];
        const glm::vec3 d = points[i] - bary[c];
        const float d2 = glm::dot(d, d);
        if (d2 < best[c]) {
            best[c] = d2;
            out[c] = points[i];
        }
    }
}

// Quadric Error Metric (Garland & Heckbert / Lindstrom 2000).
// Chaque face definit un plan n.x + d = 0 ; sa quadrique (ponderee par l'aire)
// est ajoutee a chaque cellule touchee par la face. Le representant minimise
// sum_f w_f (n_f.x + d_f)^2, soit A x = -b avec A = sum w n n^T, b = sum w d n.
// A est souvent singuliere (zone plane, arete) : on resout avec une
// pseudo-inverse tronquee centree sur le barycentre, ce qui donne la solution
// la plus proche du barycentre dans les directions non contraintes.
void computeQEM(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        const std::vector<int>& vertexCluster,
        int clusterCount,
        std::vector<glm::vec3>& out)
{
    std::vector<glm::vec3> bary;
    computeBarycenters(points, vertexCluster, clusterCount, bary);

    std::vector<Eigen::Matrix3d> A(clusterCount, Eigen::Matrix3d::Zero());
    std::vector<Eigen::Vector3d> b(clusterCount, Eigen::Vector3d::Zero());

    for (const auto& f : faces) {
        if (f.size() < 3) continue;
        const glm::dvec3 p0(points[f[0]]), p1(points[f[1]]), p2(points[f[2]]);
        glm::dvec3 n = glm::cross(p1 - p0, p2 - p0);
        const double len = glm::length(n);
        if (len < 1e-20) continue;
        const double area = 0.5 * len;
        n /= len;
        const double d = -glm::dot(n, p0);
        const Eigen::Vector3d ne(n.x, n.y, n.z);
        const Eigen::Matrix3d Af = area * ne * ne.transpose();
        const Eigen::Vector3d bf = area * d * ne;

        // Ajouter la quadrique une seule fois par cellule distincte de la face.
        int seen[3] = {-1, -1, -1};
        for (int k = 0; k < 3; ++k) {
            const int c = vertexCluster[f[k]];
            if (c == seen[0] || c == seen[1]) continue;
            seen[k] = c;
            A[c] += Af;
            b[c] += bf;
        }
    }

    out.resize(clusterCount);
    for (int c = 0; c < clusterCount; ++c) {
        const Eigen::Vector3d x0(bary[c].x, bary[c].y, bary[c].z);
        Eigen::JacobiSVD<Eigen::Matrix3d> svd(A[c], Eigen::ComputeFullU | Eigen::ComputeFullV);
        const Eigen::Vector3d s = svd.singularValues();
        if (s(0) <= 0.0) { out[c] = bary[c]; continue; }
        const double tol = 1e-3 * s(0);
        Eigen::Vector3d sInv;
        for (int k = 0; k < 3; ++k) sInv(k) = s(k) > tol ? 1.0 / s(k) : 0.0;
        // x = x0 + A^+ (-b - A x0)
        const Eigen::Vector3d rhs = -b[c] - A[c] * x0;
        const Eigen::Vector3d x = x0 + svd.matrixV() * sInv.asDiagonal() * svd.matrixU().transpose() * rhs;
        out[c] = glm::vec3(static_cast<float>(x(0)), static_cast<float>(x(1)), static_cast<float>(x(2)));
    }
}

} // namespace

void computeRepresentatives(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        const std::vector<int>& vertexCluster,
        int clusterCount,
        Representative strategy,
        std::vector<glm::vec3>& simplifiedPoints)
{
    switch (strategy) {
        case Representative::Barycenter:
            computeBarycenters(points, vertexCluster, clusterCount, simplifiedPoints);
            break;
        case Representative::QEM:
            computeQEM(points, faces, vertexCluster, clusterCount, simplifiedPoints);
            break;
        case Representative::ClosestVertex:
            computeClosestVertices(points, vertexCluster, clusterCount, simplifiedPoints);
            break;
    }
}

// ============================================================================
// Exercice 5 : reconstruction du maillage
// ============================================================================

namespace {

struct FaceKeyHash {
    size_t operator()(const std::vector<int>& v) const noexcept
    {
        size_t h = 1469598103934665603ull;
        for (int x : v) {
            h ^= static_cast<size_t>(x) + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
        }
        return h;
    }
};

} // namespace

void rebuildFaces(
        const std::vector<std::vector<int>>& faces,
        const std::vector<int>& vertexCluster,
        std::vector<std::vector<int>>& simplifiedFaces,
        int* degenerateCount,
        int* duplicateCount)
{
    simplifiedFaces.clear();
    simplifiedFaces.reserve(faces.size());
    std::unordered_set<std::vector<int>, FaceKeyHash> seen;
    seen.reserve(faces.size());

    int degenerate = 0, duplicates = 0;
    std::vector<int> newFace, key;
    for (const auto& f : faces) {
        // 1. Remplacer les indices par les identifiants de groupes.
        newFace.resize(f.size());
        for (size_t k = 0; k < f.size(); ++k) newFace[k] = vertexCluster[f[k]];

        // 2-3. Face degeneree : au moins deux indices identiques.
        key = newFace;
        std::sort(key.begin(), key.end());
        if (std::adjacent_find(key.begin(), key.end()) != key.end()) {
            ++degenerate;
            continue;
        }

        // 4. Face dupliquee : meme ensemble de sommets (quelle que soit l'orientation).
        if (!seen.insert(key).second) {
            ++duplicates;
            continue;
        }
        simplifiedFaces.push_back(newFace);
    }
    if (degenerateCount) *degenerateCount = degenerate;
    if (duplicateCount) *duplicateCount = duplicates;
}

// ============================================================================
// Pipeline complet
// ============================================================================

SimplificationResult vertexClustering(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        int resolution,
        Representative strategy)
{
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();

    SimplificationResult r;
    glm::vec3 bmin, bmax;
    computeBoundingBox(points, bmin, bmax);
    r.cellSize = computeCellSize(bmin, bmax, resolution);

    const int clusterCount = assignVerticesToCells(points, bmin, r.cellSize, r.vertexCluster);
    computeRepresentatives(points, faces, r.vertexCluster, clusterCount, strategy, r.simplifiedPoints);
    rebuildFaces(faces, r.vertexCluster, r.simplifiedFaces, &r.degenerateRemoved, &r.duplicatesRemoved);

    const auto t1 = clock::now();
    r.timeMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    return r;
}

// ============================================================================
// Utilitaires
// ============================================================================

void removeUnreferencedVertices(
        std::vector<glm::vec3>& points,
        std::vector<std::vector<int>>& faces)
{
    std::vector<int> remap(points.size(), -1);
    std::vector<glm::vec3> newPoints;
    newPoints.reserve(points.size());
    for (auto& f : faces) {
        for (int& v : f) {
            if (remap[v] < 0) {
                remap[v] = static_cast<int>(newPoints.size());
                newPoints.push_back(points[v]);
            }
            v = remap[v];
        }
    }
    points.swap(newPoints);
}

void writeOBJ(
        const std::string& path,
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces)
{
    std::ofstream out(path);
    if (!out) throw std::runtime_error("Cannot write OBJ file: " + path);
    out << "# " << points.size() << " vertices, " << faces.size() << " faces\n";
    for (const auto& p : points) out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    for (const auto& f : faces) {
        out << 'f';
        for (int v : f) out << ' ' << v + 1;
        out << '\n';
    }
}

int countConnectedComponents(int vertexCount, const std::vector<std::vector<int>>& faces)
{
    std::vector<int> parent(vertexCount);
    std::iota(parent.begin(), parent.end(), 0);
    auto find = [&](int x) {
        while (parent[x] != x) x = parent[x] = parent[parent[x]];
        return x;
    };
    std::vector<char> used(vertexCount, 0);
    for (const auto& f : faces) {
        for (size_t k = 0; k < f.size(); ++k) {
            used[f[k]] = 1;
            const int a = find(f[0]), b = find(f[k]);
            if (a != b) parent[a] = b;
        }
    }
    int count = 0;
    for (int v = 0; v < vertexCount; ++v)
        if (used[v] && find(v) == v) ++count;
    return count;
}
