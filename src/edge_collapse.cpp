#include "edge_collapse.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <queue>

#include "vertex_clustering.h" // removeUnreferencedVertices

namespace {

struct EdgeCandidate {
    double cost;
    int u, v;
    int stampU, stampV; // versions des sommets lors du calcul du cout
    bool operator>(const EdgeCandidate& o) const { return cost > o.cost; }
};

struct CollapseMesh {
    std::vector<glm::dvec3> pos;
    std::vector<std::array<int, 3>> tris;
    std::vector<char> faceAlive;
    std::vector<char> vertAlive;
    std::vector<int> stamp;                  // version de chaque sommet (invalidation paresseuse)
    std::vector<std::vector<int>> vertFaces; // faces incidentes (peut contenir des faces mortes)

    void compactFaces(int v)
    {
        auto& vf = vertFaces[v];
        vf.erase(std::remove_if(vf.begin(), vf.end(), [&](int f) {
            return !faceAlive[f] || std::find(tris[f].begin(), tris[f].end(), v) == tris[f].end();
        }), vf.end());
    }

    std::vector<int> neighbors(int v)
    {
        compactFaces(v);
        std::vector<int> n;
        for (int f : vertFaces[v])
            for (int w : tris[f])
                if (w != v) n.push_back(w);
        std::sort(n.begin(), n.end());
        n.erase(std::unique(n.begin(), n.end()), n.end());
        return n;
    }

    // Condition de lien : les voisins communs de u et v doivent etre exactement
    // les sommets opposes des faces contenant l'arete (u,v). Sinon la contraction
    // creerait une topologie non-manifold.
    bool linkConditionOK(int u, int v, const std::vector<int>& nu, const std::vector<int>& nv)
    {
        std::vector<int> common;
        std::set_intersection(nu.begin(), nu.end(), nv.begin(), nv.end(), std::back_inserter(common));
        int edgeFaces = 0;
        for (int f : vertFaces[u]) {
            const auto& t = tris[f];
            if (std::find(t.begin(), t.end(), v) != t.end()) ++edgeFaces;
        }
        return edgeFaces > 0 && static_cast<int>(common.size()) == edgeFaces;
    }

    // Refuse la contraction si une face restante voit sa normale se retourner.
    bool flipsNormals(int u, int v, const glm::dvec3& newPos)
    {
        for (int w : {u, v}) {
            for (int f : vertFaces[w]) {
                const auto& t = tris[f];
                const bool hasU = std::find(t.begin(), t.end(), u) != t.end();
                const bool hasV = std::find(t.begin(), t.end(), v) != t.end();
                if (hasU && hasV) continue; // face qui va disparaitre
                std::array<glm::dvec3, 3> p{pos[t[0]], pos[t[1]], pos[t[2]]};
                const glm::dvec3 before = glm::cross(p[1] - p[0], p[2] - p[0]);
                for (int k = 0; k < 3; ++k)
                    if (t[k] == w) p[k] = newPos;
                const glm::dvec3 after = glm::cross(p[1] - p[0], p[2] - p[0]);
                if (glm::dot(before, after) <= 0.0) return true;
            }
        }
        return false;
    }
};

} // namespace

EdgeCollapseResult edgeCollapse(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        int targetVertices)
{
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();

    CollapseMesh m;
    const int n = static_cast<int>(points.size());
    m.pos.reserve(n);
    for (const auto& p : points) m.pos.emplace_back(p);
    m.vertAlive.assign(n, 1);
    m.stamp.assign(n, 0);
    m.vertFaces.assign(n, {});
    for (const auto& f : faces) {
        if (f.size() != 3) continue;
        const int id = static_cast<int>(m.tris.size());
        m.tris.push_back({f[0], f[1], f[2]});
        m.faceAlive.push_back(1);
        for (int v : f) m.vertFaces[v].push_back(id);
    }

    // 1-2. Liste des aretes et cout = longueur.
    std::priority_queue<EdgeCandidate, std::vector<EdgeCandidate>, std::greater<>> pq;
    auto pushEdge = [&](int a, int b) {
        if (a > b) std::swap(a, b);
        pq.push({glm::length(m.pos[a] - m.pos[b]), a, b, m.stamp[a], m.stamp[b]});
    };
    // Une arete interieure est poussee deux fois (une par face) : sans consequence,
    // la seconde entree est perimee apres la premiere contraction.
    for (const auto& t : m.tris)
        for (int k = 0; k < 3; ++k) pushEdge(t[k], t[(k + 1) % 3]);

    // Seuls les sommets references par une face comptent.
    int aliveVertices = 0;
    for (int v = 0; v < n; ++v) {
        if (m.vertFaces[v].empty()) m.vertAlive[v] = 0;
        else ++aliveVertices;
    }

    EdgeCollapseResult result;
    while (aliveVertices > targetVertices && !pq.empty()) {
        // 3. Arete de cout minimal (on ignore les entrees perimees).
        const EdgeCandidate e = pq.top();
        pq.pop();
        const int u = e.u, v = e.v;
        if (!m.vertAlive[u] || !m.vertAlive[v]) continue;
        if (m.stamp[u] != e.stampU || m.stamp[v] != e.stampV) continue;

        const std::vector<int> nu = m.neighbors(u);
        const std::vector<int> nv = m.neighbors(v);
        if (!std::binary_search(nu.begin(), nu.end(), v)) continue; // plus une arete
        const glm::dvec3 mid = 0.5 * (m.pos[u] + m.pos[v]);
        if (!m.linkConditionOK(u, v, nu, nv) || m.flipsNormals(u, v, mid)) {
            // Entree abandonnee ; l'arete sera reproposee si u ou v est modifie.
            ++result.rejectedCollapses;
            continue;
        }

        // 4. Contraction : v est fusionne dans u, place au milieu de l'arete.
        m.pos[u] = mid;
        for (int f : m.vertFaces[v]) {
            if (!m.faceAlive[f]) continue;
            auto& t = m.tris[f];
            // 5. Les faces contenant u et v deviennent degenerees : on les supprime.
            if (std::find(t.begin(), t.end(), u) != t.end()) {
                m.faceAlive[f] = 0;
                continue;
            }
            for (int& w : t)
                if (w == v) w = u;
            m.vertFaces[u].push_back(f);
        }
        m.vertAlive[v] = 0;
        m.vertFaces[v].clear();
        --aliveVertices;
        ++result.collapses;
        ++m.stamp[u];
        ++m.stamp[v];

        // Un voisin qui n'a plus aucune face disparait.
        for (int w : nu) {
            m.compactFaces(w);
            if (m.vertAlive[w] && m.vertFaces[w].empty()) { m.vertAlive[w] = 0; --aliveVertices; }
        }

        // 6. Recalcul des couts : seules les aretes incidentes a u ont change de
        // longueur ; leurs anciennes entrees sont perimees (stamp[u] incremente).
        for (int w : m.neighbors(u)) pushEdge(u, w);
    }

    // Compactage du resultat.
    for (size_t f = 0; f < m.tris.size(); ++f) {
        if (!m.faceAlive[f]) continue;
        const auto& t = m.tris[f];
        result.faces.push_back({t[0], t[1], t[2]});
    }
    result.points.reserve(n);
    for (const auto& p : m.pos) result.points.emplace_back(p);
    removeUnreferencedVertices(result.points, result.faces);

    result.timeMs = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
    return result;
}
