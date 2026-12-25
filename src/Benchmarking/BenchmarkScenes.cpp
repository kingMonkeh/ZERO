#include "BenchmarkScenes.h"

#include "../Geometry/Cube.h"
#include "../Geometry/Sphere.h"
#include "../Loading/GLBLoader.h"
#include "../Loading/STLLoader.h"
#include "../Math/Utils.h"
#include <utility>

std::vector<BenchmarkScene> createBenchmarkScenes () {
  Color white {255, 255, 255};
  std::vector<BenchmarkScene> benchmarkScenes = {createDefaultScene()};

  // Scene 1: Many Objects
  Scene manyObjectsScene;
  manyObjectsScene.ambientLight = {white, 0.12f};
  manyObjectsScene.directionalLights.push_back({Vec3{0, 1, -1}.normalized(), white});

  for (int x = -10; x <= 10; x++) {
    for (int y = -10; y <= 10; y++) {
      Model object;
      object.meshes = {MeshInstance{createCube(), {{255, 0, 0}}}};
      object.position = {
          static_cast<float>(x) * 3.0f,
          static_cast<float>(y) * 3.0f,
          25.0f
      };
      object.rotation = {0, 0, 0};
      object.scale = {1, 1, 1};
      manyObjectsScene.objects.push_back(std::move(object));
    }
  }

  Camera manyObjectsCamera(
    90.0f,
    0.1f,
    {0, 0, 0},
    {0, 0, 0}
  );

  benchmarkScenes.push_back({
    "manyObjects",
    std::move(manyObjectsScene),
    manyObjectsCamera
  });

  // Scene 2: High Poly Scene
  Scene highPolygonScene;
  highPolygonScene.ambientLight = {white, 0.12f};
  highPolygonScene.directionalLights.push_back({Vec3{0, 1, -1}.normalized(), white});

  Model highPolygonObject;
  highPolygonObject.meshes = {MeshInstance{loadBinarySTL("assets/porolick.stl", true), {{255, 0, 0}, 0.5f, 32.0f}}};
  highPolygonObject.position = {0, 0, 25};
  highPolygonObject.rotation = {
    toRadians(270.0f),
    toRadians(180.0f),
    0
  };
  highPolygonObject.scale = {0.15f, 0.15f, 0.15f};
  highPolygonScene.objects.push_back(std::move(highPolygonObject));

  Camera highPolygonCamera(
    90.0f,
    0.1f,
    {0, 10.0f, 0},
    {0, 0, 0}
  );

  benchmarkScenes.push_back({
    "highPoly",
    std::move(highPolygonScene),
    highPolygonCamera
  });


  // Scene 3: Large Objects Scene
  Scene largeObjectsScene;
  largeObjectsScene.ambientLight = {white, 0.12f};
  largeObjectsScene.directionalLights.push_back({Vec3{0, 1, -1}.normalized(), white});

  Model largeSphereObject;
  largeSphereObject.meshes = {MeshInstance{createSphere(), {{255, 255, 0}}}};
  largeSphereObject.position = {0, 0, 7};
  largeSphereObject.rotation = {0, 0, 0};
  largeSphereObject.scale = {10, 5, 5};
  largeObjectsScene.objects.push_back(std::move(largeSphereObject));

  Camera largeObjectsCamera(
    90.0f,
    0.1f,
    {0, 0, 0},
    {0, 0, 0}
  );

  benchmarkScenes.push_back({
    "largeObjects",
    std::move(largeObjectsScene),
    largeObjectsCamera
  });

  return benchmarkScenes;

}

BenchmarkScene createDefaultScene() {
    Color red = {255, 0, 0};
    Color blue = {0, 255, 0};
    Color green = {0, 0, 255};
    Color white = {255, 255, 255};

    Scene scene;
    scene.ambientLight = {white, 0.12f};
    scene.directionalLights.push_back({Vec3{0, 1, -1}.normalized(), white});
    scene.objects.push_back(Model{{MeshInstance{createCube(), {{255, 0, 0}}}}, {0, 0, 5}, {toRadians(270.0f), toRadians(30.0f), 0}, {1.0f, 1.0f, 1.0f}});
    scene.objects.push_back(Model{{MeshInstance{createCube(), {{0, 255, 0}}}}, {5, 0, 5}, {toRadians(255.0f), 0, 0}, {1.0f, 1.0f, 1.0f}});
    scene.objects.push_back(Model{{MeshInstance{createCube(), {{0, 0, 255}}}}, {-3, 0, 5}, {toRadians(270.0f), 0, 0}, {1.0f, 1.0f, 1.0f}});
    scene.objects.push_back(Model{{MeshInstance{createSphere(), {{255, 255, 0}}}}, {3, 0, 8}, {0, 0, 0}, {1.0f, 1.0f, 1.0f}});
    scene.objects.push_back(Model{{MeshInstance{loadBinarySTL("assets/porolick.stl", true), {{255, 0, 0}, 0.5f, 32.0f}}}, {10, -5, 25}, {toRadians(270.0f), toRadians(210.0f), toRadians(0.0f)}, {0.1f, 0.1f, 0.1f}});
    
    Model greedent = GLBLoader::loadModel(GLBLoader::load("assets/Greedent_no_berries.glb"));
    greedent.position = {-11, -5, 20};
    greedent.rotation = {toRadians(0.0f), toRadians(140.0f), toRadians(0.0f)};
    greedent.scale = {10.0f, 10.0f, 10.0f};
    scene.objects.push_back(greedent);

    float cameraNearPlane = 0.1f;
    Vec3 cameraPosition {3, 3, 0};
    Vec3 cameraRotation {0, 0, 0};
    Camera camera (90.0f, cameraNearPlane, cameraPosition, cameraRotation);

    return {"default", std::move(scene), camera};
}
