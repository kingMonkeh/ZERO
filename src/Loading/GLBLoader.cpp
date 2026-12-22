#include "GLBLoader.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <vector>
#include "../Geometry/Mesh.h"

struct GLBHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t length;
};

struct GLBChunkHeader {
    uint32_t length;
    uint32_t type;
};

static const uint8_t* getAccessorData(
    const GLBData& data,
    int accessorIndex
) {
    // 1. Find the accessor in the JSON
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    // 2. Get the bufferView index
    int bufferViewIndex = accessor["bufferView"];

    // 3. Find the bufferView in the JSON
    const auto& bufferView =
        data.json["bufferViews"][bufferViewIndex];

    // 4. Get the byte offsets
    int viewOffset = bufferView.value("byteOffset", 0);
    int accessorOffset = accessor.value("byteOffset", 0);

    // 5. Locate the actual binary data
    return data.binary.data() + viewOffset + accessorOffset;
}

constexpr uint32_t GLB_MAGIC = 0x46546C67;
constexpr uint32_t JSON_CHUNK = 0x4E4F534A;
constexpr uint32_t BIN_CHUNK = 0x004E4942;

GLBData GLBLoader::load(const std::string& filepath) {
    std::ifstream file(filepath, std::ios::binary);

    if (!file.is_open()) {
        throw std::runtime_error("Failed to open GLB: " + filepath);
    }

    GLBHeader header{};

    file.read(
        reinterpret_cast<char*>(&header),
        sizeof(header)
    );

    if (!file || header.magic != GLB_MAGIC) {
        throw std::runtime_error("Invalid GLB file");
    }

    if (header.version != 2) {
        throw std::runtime_error("Unsupported GLB version");
    }

    std::cout << "GLB version: " << header.version << '\n';
    std::cout << "GLB size: " << header.length << " bytes\n";

    GLBData data;

    uint64_t bytesRead = sizeof(GLBHeader);

    while (bytesRead < header.length) {
        GLBChunkHeader chunk{};

        if (header.length - bytesRead < sizeof(chunk)) {
            throw std::runtime_error("Invalid GLB chunk header");
        }

        file.read(
            reinterpret_cast<char*>(&chunk),
            sizeof(chunk)
        );

        if (!file) {
            throw std::runtime_error("Failed to read chunk header");
        }

        bytesRead += sizeof(chunk);

        if (chunk.length > header.length - bytesRead) {
            throw std::runtime_error("Invalid GLB chunk length");
        }

        if (chunk.type == JSON_CHUNK) {
            std::string jsonText(chunk.length, '\0');

            file.read(jsonText.data(), chunk.length);

            if (!file) {
                throw std::runtime_error("Failed to read JSON chunk");
            }

            data.json = nlohmann::json::parse(jsonText);
        }
        else if (chunk.type == BIN_CHUNK) {
            data.binary.resize(chunk.length);

            file.read(
                reinterpret_cast<char*>(data.binary.data()),
                chunk.length
            );

            if (!file) {
                throw std::runtime_error("Failed to read binary chunk");
            }
        }
        else {
            file.seekg(chunk.length, std::ios::cur);

            if (!file) {
                throw std::runtime_error("Failed to skip chunk");
            }
        }

        bytesRead += chunk.length;
    }

    if (data.json.is_null()) {
        throw std::runtime_error("Missing GLB JSON chunk");
    }

    return data;
}

static std::vector<Vec3> loadVertices(
    const GLBData& data,
    int accessorIndex
) {
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    int count = accessor["count"];

    const uint8_t* ptr =
        getAccessorData(data, accessorIndex);

    std::vector<Vec3> vertices;

    for (int i = 0; i < count; i++) {
        float position[3];

        std::memcpy(
            position,
            ptr + i * 3 * sizeof(float),
            3 * sizeof(float)
        );

        vertices.push_back({
            position[0],
            position[1],
            position[2]
        });
    }

    return vertices;
}

static std::vector<Triangle> loadTriangles(
    const GLBData& data,
    int accessorIndex
) {
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    int count = accessor["count"];
    int componentType = accessor["componentType"];

    const uint8_t* ptr =
        getAccessorData(data, accessorIndex);

    std::vector<Triangle> triangles;

    for (int i = 0; i < count; i += 3) {
        uint32_t indices[3];

        switch (componentType) {

        case 5121: {
            uint8_t values[3];

            std::memcpy(
                values,
                ptr + i * sizeof(uint8_t),
                3 * sizeof(uint8_t)
            );

            indices[0] = values[0];
            indices[1] = values[1];
            indices[2] = values[2];

            break;
        }

        case 5123: {
            uint16_t values[3];

            std::memcpy(
                values,
                ptr + i * sizeof(uint16_t),
                3 * sizeof(uint16_t)
            );

            indices[0] = values[0];
            indices[1] = values[1];
            indices[2] = values[2];

            break;
        }

        case 5125: {
            std::memcpy(
                indices,
                ptr + i * sizeof(uint32_t),
                3 * sizeof(uint32_t)
            );

            break;
        }

        default:
            throw std::runtime_error(
                "Unsupported index component type"
            );
        }

        triangles.push_back({
            static_cast<int>(indices[0]),
            static_cast<int>(indices[1]),
            static_cast<int>(indices[2])
        });
    }

    return triangles;
}

std::vector<Mesh> GLBLoader::loadMeshes (const GLBData& data) {
    std::vector<Mesh> meshes;

    for (const auto& jsonMesh : data.json["meshes"]) {

        for (const auto& primitive : jsonMesh["primitives"]) {

            Mesh mesh;

            int vertexAccessor =
                primitive["attributes"]["POSITION"];

            int triangleAccessor =
                primitive["indices"];

            mesh.vertices =
                loadVertices(data, vertexAccessor);

            mesh.triangles =
                loadTriangles(data, triangleAccessor);

            meshes.push_back(mesh);
        }
    }

    return meshes;
}
