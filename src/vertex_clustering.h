#pragma once
// Simplification par Vertex Clustering (TP5 - HAI714I)
// Exercices 2 a 5 + choix du representant (barycentre / QEM / sommet le plus proche).

#include <string>
#include <vector>

#include <glm/glm.hpp>

// --- Exercice 2 : grille reguliere ------------------------------------------

void computeBoundingBox(
        const std::vector<glm::vec3>& points,
        glm::vec3& bmin,
        glm::vec3& bmax);

// Taille d'une cellule : h = max(Lx, Ly, Lz) / R
float computeCellSize(const glm::vec3& bmin, const glm::vec3& bmax, int resolution);

glm::ivec3 getGridCoordinates(
        const glm::vec3& p,
        const glm::vec3& bmin,
        float cellSize);

// --- Exercice 3 : affectation des sommets aux cellules ----------------------

// Remplit vertexCluster (un identifiant de groupe par sommet original) et
// renvoie le nombre de groupes (cellules occupees).
int assignVerticesToCells(
        const std::vector<glm::vec3>& points,
        const glm::vec3& bmin,
        float cellSize,
        std::vector<int>& vertexCluster);

// --- Exercice 4 / 4.5 : sommets representatifs ------------------------------

enum class Representative {
    Barycenter = 0,   // moyenne des sommets de la cellule (Ex. 4)
    QEM = 1,          // minimise l'erreur quadrique des plans incidents (Ex. 4.5)
    ClosestVertex = 2 // sommet original le plus proche du barycentre (Ex. 4.5)
};

const char* representativeName(Representative r);

void computeRepresentatives(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        const std::vector<int>& vertexCluster,
        int clusterCount,
        Representative strategy,
        std::vector<glm::vec3>& simplifiedPoints);

// --- Exercice 5 : reconstruction --------------------------------------------

// Remplace les indices par les identifiants de groupes, supprime les triangles
// degeneres et les faces dupliquees. Renvoie le nombre de faces degenerees supprimees
// (via degenerateCount) et de doublons supprimes (via duplicateCount).
void rebuildFaces(
        const std::vector<std::vector<int>>& faces,
        const std::vector<int>& vertexCluster,
        std::vector<std::vector<int>>& simplifiedFaces,
        int* degenerateCount = nullptr,
        int* duplicateCount = nullptr);

// --- Pipeline complet --------------------------------------------------------

struct SimplificationResult {
    std::vector<glm::vec3> simplifiedPoints;
    std::vector<std::vector<int>> simplifiedFaces;
    std::vector<int> vertexCluster;
    float cellSize = 0.f;
    int degenerateRemoved = 0;
    int duplicatesRemoved = 0;
    double timeMs = 0.0; // temps total de simplification
};

SimplificationResult vertexClustering(
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces,
        int resolution,
        Representative strategy = Representative::Barycenter);

// --- Utilitaires -------------------------------------------------------------

// Supprime les sommets non references par aucune face et reindexe les faces.
void removeUnreferencedVertices(
        std::vector<glm::vec3>& points,
        std::vector<std::vector<int>>& faces);

void writeOBJ(
        const std::string& path,
        const std::vector<glm::vec3>& points,
        const std::vector<std::vector<int>>& faces);

// Nombre de composantes connexes (sommets relies par des faces).
int countConnectedComponents(int vertexCount, const std::vector<std::vector<int>>& faces);
