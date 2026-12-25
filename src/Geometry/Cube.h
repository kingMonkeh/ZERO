#pragma once

#include "Mesh.h"

inline Mesh createCube() {
    Mesh cube;

    // Front face (-Z)
    cube.vertices.insert(cube.vertices.end(), {
        {-1, -1, -1},
        { 1, -1, -1},
        { 1,  1, -1},
        {-1,  1, -1}
    });

    // Back face (+Z)
    cube.vertices.insert(cube.vertices.end(), {
        {-1, -1,  1},
        { 1, -1,  1},
        { 1,  1,  1},
        {-1,  1,  1}
    });

    // Left face (-X)
    cube.vertices.insert(cube.vertices.end(), {
        {-1, -1, -1},
        {-1, -1,  1},
        {-1,  1,  1},
        {-1,  1, -1}
    });

    // Right face (+X)
    cube.vertices.insert(cube.vertices.end(), {
        { 1, -1, -1},
        { 1, -1,  1},
        { 1,  1,  1},
        { 1,  1, -1}
    });

    // Bottom face (-Y)
    cube.vertices.insert(cube.vertices.end(), {
        {-1, -1, -1},
        { 1, -1, -1},
        { 1, -1,  1},
        {-1, -1,  1}
    });

    // Top face (+Y)
    cube.vertices.insert(cube.vertices.end(), {
        {-1,  1, -1},
        { 1,  1, -1},
        { 1,  1,  1},
        {-1,  1,  1}
    });

    cube.triangles = {
        // Front (-Z), vertices 0-3
        {0, 2, 1}, {0, 3, 2},

        // Back (+Z), vertices 4-7
        {4, 5, 6}, {4, 6, 7},

        // Left (-X), vertices 8-11
        {8, 9, 10}, {8, 10, 11},

        // Right (+X), vertices 12-15
        {12, 14, 13}, {12, 15, 14},

        // Bottom (-Y), vertices 16-19
        {16, 17, 18}, {16, 18, 19},

        // Top (+Y), vertices 20-23
        {20, 22, 21}, {20, 23, 22}
    };

    cube.generateNormals();

    return cube;
}
