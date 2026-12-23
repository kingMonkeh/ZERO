#include "Renderer.h"

#include "Clipping.h"
#include "Culling.h"
#include "Lighting/Lambertian.h"

#include "../Math/Transform.h"
#include "../Math/Utils.h"

#include <vector>

RenderStats renderScene(
  Framebuffer& framebuffer,
  const Scene& scene,
  const Camera& camera,
  const RenderConfig& config
) {

    int width = framebuffer.getWidth();
    int height = framebuffer.getHeight();

    Color white {255, 255, 255};
    framebuffer.clear(white);

    RenderStats stats;

    std::vector<RasterTriangle> rasterTriangles;

    for (const Model& object : scene.objects) {

        Mat4 transformMatrix = createTransformMatrix(object.position, object.rotation, object.scale);

        for (const MeshInstance& meshInstance : object.meshes) {

            const Mesh& mesh = meshInstance.mesh;
            std::vector<Vec3> transformedVertices;
            transformedVertices.reserve(mesh.vertices.size());

            for (const Vec3& vertex : mesh.vertices) {
                Vec3 translated = transformMatrix.transformPoint(vertex);
                transformedVertices.push_back(translated);   
            }

            const Texture* texture = nullptr;
            if (meshInstance.material.texture.has_value()) {
                texture = &meshInstance.material.texture.value();
            }

            for (const Triangle& triangle : mesh.triangles) {

                const Vec3& a = transformedVertices[triangle.a];
                const Vec3& b = transformedVertices[triangle.b];
                const Vec3& c = transformedVertices[triangle.c];

                Vec2 uvA {0.0f, 0.0f};
                Vec2 uvB {0.0f, 0.0f};
                Vec2 uvC {0.0f, 0.0f};

                if (!mesh.uvs.empty()) {
                    uvA = mesh.uvs[triangle.a];
                    uvB = mesh.uvs[triangle.b];
                    uvC = mesh.uvs[triangle.c];
                }

                Triangle3D worldSpaceTriangle {a, b, c};

                Triangle3D cameraSpaceTriangle {
                    camera.worldToCamera(a),
                    camera.worldToCamera(b),
                    camera.worldToCamera(c),
                    uvA, uvB, uvC
                };

                // Back-face culling - {0, 0, 0} represents camera position after worldToCamera transformation
                if (isBackFacing(cameraSpaceTriangle.a, cameraSpaceTriangle.b, cameraSpaceTriangle.c, {0, 0, 0})) {
                    stats.culledCount++;
                    continue;
                }

                // Lighting
                Vec3 normal = worldSpaceTriangle.getNormal();
                Vec3 triangleSurfaceCenter = worldSpaceTriangle.getMiddle();
                Vec3 cameraDirection = (camera.getPosition() - triangleSurfaceCenter).normalized();
                LightingResult lighting = calculateIllumination(normal, cameraDirection, meshInstance.material, scene);

                std::vector<Triangle3D> clippedTriangles = clipTriangleAgainstNearPlane(cameraSpaceTriangle, camera.getNearPlane());

                for (const Triangle3D& clippedTriangle : clippedTriangles) {
                    stats.triangleCount++;
                    Vec2 p1_projected = camera.project(clippedTriangle.a, width, height);
                    Vec2 p2_projected = camera.project(clippedTriangle.b, width, height);
                    Vec2 p3_projected = camera.project(clippedTriangle.c, width, height);

                    rasterTriangles.push_back({
                        p1_projected, p2_projected, p3_projected,
                        clippedTriangle.a.z, clippedTriangle.b.z, clippedTriangle.c.z,
                        clippedTriangle.uvA, clippedTriangle.uvB, clippedTriangle.uvC,
                        meshInstance.material.albedo, texture, lighting
                    });
                }

            }

        }

    }

    if (config.multiThreaded) {
        stats.rasterStats = framebuffer.drawTrianglesMultithreaded(rasterTriangles, config.tileSize, config.threadCount);
    }
    else {
        for (const RasterTriangle& triangle : rasterTriangles) {
            RasterStats triangleStats = framebuffer.drawTriangle(triangle);
            stats.rasterStats.add(triangleStats);
        }
    }

    return stats;

}
