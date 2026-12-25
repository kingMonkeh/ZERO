#include "GLBLoader.h"

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <vector>
#include <utility>
#include "../External/stb_image.h"
#include "../Math/Mat4.h"
#include "../Math/Transform.h"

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

static std::vector<Vec3> loadVec3s(
    const GLBData& data,
    int accessorIndex
) {
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    int bufferViewIndex = accessor["bufferView"];

    const auto& bufferView =
        data.json["bufferViews"][bufferViewIndex];

    int count = accessor["count"];

    int stride = bufferView.value(
        "byteStride",
        3 * static_cast<int>(sizeof(float))
    );

    const uint8_t* ptr =
        getAccessorData(data, accessorIndex);

    std::vector<Vec3> vertices;
    vertices.reserve(count);

    for (int i = 0; i < count; i++) {
        float position[3];

        std::memcpy(
            position,
            ptr + i * stride,
            sizeof(position)
        );

        vertices.push_back({
            position[0],
            position[1],
            position[2]
        });
    }

    return vertices;
}

static std::vector<Vec2> loadUVs(
    const GLBData& data,
    int accessorIndex
) {
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    int bufferViewIndex = accessor["bufferView"];

    const auto& bufferView =
        data.json["bufferViews"][bufferViewIndex];

    int count = accessor["count"];

    int stride = bufferView.value(
        "byteStride",
        2 * static_cast<int>(sizeof(float))
    );

    const uint8_t* ptr =
        getAccessorData(data, accessorIndex);

    std::vector<Vec2> uvs;
    uvs.reserve(count);

    for (int i = 0; i < count; i++) {
        float uv[2];

        std::memcpy(
            uv,
            ptr + i * stride,
            sizeof(uv)
        );

        uvs.push_back({
            uv[0],
            uv[1]
        });
    }

    return uvs;
}

static Texture loadTexture(
    const GLBData& data,
    int textureIndex
) {
    // Find the texture.
    const auto& texture =
        data.json["textures"][textureIndex];

    // Find the image referenced by the texture.
    int imageIndex = texture["source"];

    const auto& image =
        data.json["images"][imageIndex];

    // Find where the image is stored in the binary chunk.
    int bufferViewIndex = image["bufferView"];

    const auto& bufferView =
        data.json["bufferViews"][bufferViewIndex];

    int offset = bufferView.value("byteOffset", 0);
    int length = bufferView["byteLength"];

    const uint8_t* ptr =
        data.binary.data() + offset;

    // Decode the image into raw RGBA pixels.
    int width, height, channels;

    stbi_uc* pixels = stbi_load_from_memory(
        ptr,
        length,
        &width,
        &height,
        &channels,
        4
    );

    if (!pixels) {
        throw std::runtime_error(
            "Failed to decode GLB texture"
        );
    }

    Texture result;

    result.width = width;
    result.height = height;

    result.pixels.assign(
        pixels,
        pixels + width * height * 4
    );

    // Free stb's temporary allocation.
    stbi_image_free(pixels);

    return result;
}

static Material loadMaterial(
    const GLBData& data,
    int materialIndex
) {
    Material material;

    const auto& jsonMaterial =
        data.json["materials"][materialIndex];

    if (jsonMaterial.contains("pbrMetallicRoughness")) {
        const auto& pbr =
            jsonMaterial["pbrMetallicRoughness"];

        if (pbr.contains("baseColorTexture")) {
            int textureIndex =
                pbr["baseColorTexture"]["index"];

            material.texture =
                loadTexture(data, textureIndex);
        }
    }

    return material;
}

static std::vector<Triangle> loadTriangles(
    const GLBData& data,
    int accessorIndex
) {
    const auto& accessor =
        data.json["accessors"][accessorIndex];

    int count = accessor["count"];
    if (count % 3 != 0) {
        throw std::runtime_error("GLB triangle index count isn't divisible by 3");
    }
    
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

static Mat4 getNodeTransform(const nlohmann::json& node) {
    // glTF can provide a complete 4x4 matrix.
    if (node.contains("matrix")) {
        Mat4 result = Mat4::identity();

        const auto& matrix = node["matrix"];

        // glTF stores matrices in column-major order.
        // Our Mat4 uses m[row][column].
        for (int row = 0; row < 4; row++) {
            for (int col = 0; col < 4; col++) {
                result.m[row][col] = matrix[col * 4 + row];
            }
        }

        return result;
    }

    // Otherwise, read translation, rotation and scale.
    auto translation = node.value(
        "translation",
        std::vector<float>{0, 0, 0}
    );

    auto rotation = node.value(
        "rotation",
        std::vector<float>{0, 0, 0, 1}
    );

    auto scale = node.value(
        "scale",
        std::vector<float>{1, 1, 1}
    );

    float x = rotation[0];
    float y = rotation[1];
    float z = rotation[2];
    float w = rotation[3];

    // Convert the glTF quaternion into a rotation matrix.
    Mat4 rotationMatrix = Mat4::identity();

    rotationMatrix.m[0][0] = 1 - 2 * (y * y + z * z);
    rotationMatrix.m[0][1] = 2 * (x * y - z * w);
    rotationMatrix.m[0][2] = 2 * (x * z + y * w);

    rotationMatrix.m[1][0] = 2 * (x * y + z * w);
    rotationMatrix.m[1][1] = 1 - 2 * (x * x + z * z);
    rotationMatrix.m[1][2] = 2 * (y * z - x * w);

    rotationMatrix.m[2][0] = 2 * (x * z - y * w);
    rotationMatrix.m[2][1] = 2 * (y * z + x * w);
    rotationMatrix.m[2][2] = 1 - 2 * (x * x + y * y);

    Vec3 position{
        translation[0],
        translation[1],
        translation[2]
    };

    Vec3 scaleAmount{
        scale[0],
        scale[1],
        scale[2]
    };

    return translationMatrix(position)
         * rotationMatrix
         * scaleMatrix(scaleAmount);
}

static void loadNode(
    const GLBData& data,
    int nodeIndex,
    const Mat4& parentTransform,
    Model& model
) {
    const auto& node = data.json["nodes"][nodeIndex];

    // Calculate this node's world transformation.
    Mat4 localTransform = getNodeTransform(node);

    Mat4 worldTransform =
        parentTransform * localTransform;

    Mat4 normalMatrix = worldTransform.getNormalMatrix();

    // Does this node contain a mesh?
    if (node.contains("mesh")) {
        int meshIndex = node["mesh"];

        const auto& jsonMesh =
            data.json["meshes"][meshIndex];

        // A mesh can contain multiple primitives.
        for (const auto& primitive : jsonMesh["primitives"]) {
            // We currently only support triangle primitives.
            int mode = primitive.value("mode", 4);

            if (mode != 4) {
                throw std::runtime_error(
                    "Unsupported GLB primitive mode"
                );
            }

            MeshInstance instance;

            int vertexAccessor =
                primitive["attributes"]["POSITION"];

            instance.mesh.vertices =
                loadVec3s(data, vertexAccessor);

            if (primitive["attributes"].contains("NORMAL")) {
                int normalAccessor =
                    primitive["attributes"]["NORMAL"];

                instance.mesh.normals =
                    loadVec3s(data, normalAccessor);
            }

            if (primitive["attributes"].contains("TEXCOORD_0")) {
                int uvAccessor =
                    primitive["attributes"]["TEXCOORD_0"];

                instance.mesh.uvs =
                    loadUVs(data, uvAccessor);
            }

            if (primitive.contains("material")) {
                int materialIndex = primitive["material"];

                instance.material =
                    loadMaterial(data, materialIndex);
            }

            if (primitive.contains("indices")) {
                int triangleAccessor = primitive["indices"];

                instance.mesh.triangles =
                    loadTriangles(data, triangleAccessor);
            }
            else {
                // glTF allows primitives without an index accessor.
                // In that case, vertices are already sequential.
                const auto& vertices = instance.mesh.vertices;

                for (int i = 0; i + 2 < vertices.size(); i += 3) {
                    instance.mesh.triangles.push_back({
                        i,
                        i + 1,
                        i + 2
                    });
                }
            }

            // Bake the accumulated node transformation into every vertex.
            for (Vec3& vertex : instance.mesh.vertices) {
                vertex = worldTransform.transformPoint(vertex);
            }

            // Transform existing normals using the normal matrix.
            if (!instance.mesh.normals.empty()) {
                for (Vec3& normal : instance.mesh.normals) {
                    normal = normalMatrix.transformDirection(normal).normalized();
                }
            }
            else {
                // If the GLB doesn't provide normals, generate them
                // using the already-transformed vertices.
                instance.mesh.generateNormals();
            }

            if (!instance.mesh.normals.empty() &&
                instance.mesh.normals.size() != instance.mesh.vertices.size()) {
                throw std::runtime_error("GLB normal count doesn't match vertex count");
            }

            if (!instance.mesh.uvs.empty() &&
                instance.mesh.uvs.size() != instance.mesh.vertices.size()) {
                throw std::runtime_error("GLB UV count doesn't match vertex count");
            }

            model.meshes.push_back(std::move(instance));
        }
    }

    // Recursively load this node's children.
    if (node.contains("children")) {
        for (int childIndex : node["children"]) {
            loadNode(
                data,
                childIndex,
                worldTransform,
                model
            );
        }
    }
}

Model GLBLoader::loadModel(const GLBData& data) {
    Model model;

    model.position = {0, 0, 0};
    model.rotation = {0, 0, 0};
    model.scale = {1, 1, 1};

    // Find the default scene.
    int sceneIndex = data.json.value("scene", 0);

    if (!data.json.contains("scenes") ||
        sceneIndex >= data.json["scenes"].size()) {
        throw std::runtime_error("Invalid GLB scene");
    }

    const auto& scene = data.json["scenes"][sceneIndex];

    // Begin traversal with an identity parent transformation.
    Mat4 identity = Mat4::identity();

    // Load every root node.
    for (int nodeIndex : scene["nodes"]) {
        loadNode(
            data,
            nodeIndex,
            identity,
            model
        );
    }

    return model;
}
