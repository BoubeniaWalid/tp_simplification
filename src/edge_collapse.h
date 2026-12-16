#pragma once
// Bonus 5.3 : simplification par contraction d'aretes (Edge Collapse).
// Cout = longueur de l'arete, nouveau sommet = milieu de l'arete.

#include <vector>

#include <glm/glm.hpp>

struct EdgeCollapseResult {
    std::vector<glm::vec3> points;
    std::vector<std::vector<int>> faces;
    int collapses = 0;        // nombre de contractions effectuees
    int rejectedCollapses = 0; // contractions refusees (topologie / retournement)
    double timeMs = 0.0;
};

// Contracte les aretes les plus courtes jusqu'a ce qu'il reste targetVertices sommets
// (ou qu'aucune contraction valide ne soit possible). Les maillages d'entree doivent
// etre triangulaires.
EdgeCollapseResult edgeCollapse(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        int targetVertices);
