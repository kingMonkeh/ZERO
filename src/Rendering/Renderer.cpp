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

        for (const MeshInstance& meshInstance : object.meshes) {

            const Mesh& mesh = meshInstance.mesh;
            std::vector<Vec3> transformedVertices;
            transformedVertices.reserve(mesh.vertices.size());

            for (const Vec3& vertex : mesh.vertices) {
                Vec3 scaled = scale(vertex, object.scale);
                Vec3 rotated = rotateX(scaled, object.rotation.x);
                rotated = rotateY(rotated, object.rotation.y);
                rotated = rotateZ(rotated, object.rotation.z);
                Vec3 translated = translate(rotated, object.position);
                transformedVertices.push_back(translated);
            }

            for (const Triangle& triangle : mesh.triangles) {

                const Vec3& a = transformedVertices[triangle.a];
                const Vec3& b = transformedVertices[triangle.b];
                const Vec3& c = transformedVertices[triangle.c];

                Triangle3D worldSpaceTriangle {a, b, c};

                Triangle3D cameraSpaceTriangle {
                    camera.worldToCamera(a),
                    camera.worldToCamera(b),
                    camera.worldToCamera(c)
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
                Color finalColor = applyIllumination(meshInstance.material.albedo, lighting);

                std::vector<Triangle3D> clippedTriangles = clipTriangleAgainstNearPlane(cameraSpaceTriangle, camera.getNearPlane());

                for (const Triangle3D& clippedTriangle : clippedTriangles) {
                    stats.triangleCount++;
                    Vec2 p1_projected = camera.project(clippedTriangle.a, width, height);
                    Vec2 p2_projected = camera.project(clippedTriangle.b, width, height);
                    Vec2 p3_projected = camera.project(clippedTriangle.c, width, height);

                    rasterTriangles.push_back({
                        p1_projected, p2_projected, p3_projected,
                        clippedTriangle.a.z, clippedTriangle.b.z, clippedTriangle.c.z,
                        finalColor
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
            RasterStats triangleStats = framebuffer.drawTriangle(
                triangle.a, triangle.b, triangle.c,
                triangle.zA, triangle.zB, triangle.zC,
                triangle.color
            );

            stats.rasterStats.add(triangleStats);
        }
    }

    return stats;

}
