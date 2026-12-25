
#include "STLLoader.h"

#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <limits>
#include <map>
#include <array>
#include <algorithm>

static_assert(sizeof(float) == 4, "STL requires 32-bit floats");
static_assert(std::numeric_limits<float>::is_iec559, "STL requires IEEE 754 floating-point");

Mesh loadBinarySTL(const std::string& filepath, bool reverseWinding) {
    std::ifstream file(filepath, std::ios::binary);

    if (!file) {
        throw std::runtime_error("Could not open STL file: " + filepath);
    }

    file.seekg(80);

    uint32_t triangleCount;

    file.read(
        reinterpret_cast<char*>(&triangleCount),
        sizeof(triangleCount)
    );

    if (!file) {
        throw std::runtime_error("Invalid STL header.");
    }

    Mesh mesh;

    mesh.triangles.reserve(triangleCount);

    // Position -> vertex index
    std::map<std::array<float, 3>, int> vertexMap;

    for (uint32_t i = 0; i < triangleCount; i++) {

        // Ignore the stored face normal.
        float normal[3];

        file.read(
            reinterpret_cast<char*>(normal),
            sizeof(normal)
        );

        int indices[3];

        for (int j = 0; j < 3; j++) {

            std::array<float, 3> vertex;

            file.read(
                reinterpret_cast<char*>(vertex.data()),
                sizeof(float) * 3
            );

            if (!file) {
                throw std::runtime_error(
                    "Invalid STL triangle data."
                );
            }

            auto it = vertexMap.find(vertex);

            if (it != vertexMap.end()) {

                // Vertex already exists.
                indices[j] = it->second;

            } 
            else {

                // New unique vertex.
                int index = static_cast<int>(
                    mesh.vertices.size()
                );

                mesh.vertices.push_back({
                    vertex[0],
                    vertex[1],
                    vertex[2]
                });

                vertexMap[vertex] = index;

                indices[j] = index;
            }
        }

        mesh.triangles.push_back({
            indices[0],
            indices[1],
            indices[2]
        });

        file.seekg(2, std::ios::cur);

        if (!file) {
            throw std::runtime_error(
                "Invalid STL triangle data."
            );
        }
    }

    if (reverseWinding) {
        for (Triangle& triangle : mesh.triangles) {
            std::swap(triangle.b, triangle.c);
        }
    }

    mesh.generateNormals();

    return mesh;
}
