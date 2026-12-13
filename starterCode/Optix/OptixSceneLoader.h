#pragma once

#include "ISceneLoader.h"
#include "Params.h"

#include <iostream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

// Camera from the scene file
struct SceneCamera
{
  float3 position        = { 0.0f, 0.0f, 0.0f };
  float3 viewDir         = { 0.0f, 0.0f, -1.0f };
  float  focalLength     = 1.0f;
  float  imagePlaneWidth = 0.5f;
};

// Everything parsed from the scene file, as flat arrays
struct SceneData
{
  // Triangles: 3 vertices per triangle
  std::vector<float3> triVertices;
  std::vector<int>    triMaterial;

  // Spheres
  std::vector<float3> sphereCenters;
  std::vector<float>  sphereRadii;
  std::vector<int>    sphereMaterial;

  std::vector<Material>   materials;
  std::vector<PointLight> lights;
  SceneCamera camera;
  float3 bgColor = { 0.0f, 0.0f, 0.0f };
};

class OptixSceneLoader : public ISceneLoader
{
public:
  OptixSceneLoader(SceneData &sceneToFill)
    : m_scene(sceneToFill)
  {
    // Default material at index 0 for shapes with a missing shader
    m_scene.materials.push_back({ { 0.5f, 0.5f, 0.5f }, { 0.0f, 0.0f, 0.0f }, 1.0f, 0.0f });
  }

  void reserveCameras(size_t count) override {}
  void reserveLights(size_t count) override { m_scene.lights.reserve(count); }
  void reserveShapes(size_t count) override {}
  void reserveShaders(size_t count) override { m_scene.materials.reserve(count + 1); }
  void reserveTextures(size_t count) override {}

  void setSceneParams(const SceneParams &sparams) override
  {
    m_scene.bgColor = toFloat3(sparams.bgColor);
  }

  void addCamera(const std::string &name, const std::string &type, const vec &pos, const vec &viewDir, float focalLength, float imagePlaneWidth) override
  {
    // Only use the first camera
    if (m_hasCamera) {
      std::cerr << "Warning: skipping extra camera " << name << std::endl;
      return;
    }
    m_scene.camera.position        = toFloat3(pos);
    m_scene.camera.viewDir         = toFloat3(viewDir);
    m_scene.camera.focalLength     = focalLength;
    m_scene.camera.imagePlaneWidth = imagePlaneWidth;
    m_hasCamera = true;
  }

  void addPointLight(const vec &pos, const vec &intensity) override
  {
    m_scene.lights.push_back({ toFloat3(pos), toFloat3(intensity) });
  }

  void addAreaLight(const vec &pos, const vec &color, const vec &normal, float width, float length) override
  {
    warnOnce("area lights");
  }

  void addShader(const ShaderDesc &shaderDesc) override
  {
    Material mat;
    mat.diffuse    = toFloat3(shaderDesc.diffuse.data);
    mat.specular   = toFloat3(shaderDesc.specular.data);
    mat.phongExp   = shaderDesc.phongExp;
    mat.mirrorCoef = shaderDesc.mirrorCoef;

    // Mirror shaders reflect fully unless told otherwise
    if (shaderDesc.type == "Mirror" && mat.mirrorCoef == 0.0f) {
      mat.mirrorCoef = 1.0f;
    }

    if (shaderDesc.type == "BlinnPhong" || shaderDesc.type == "Phong") {
      mat.shadeType = BLINNPHONG;
    } else if (shaderDesc.type == "Mirror") {
      mat.shadeType = MIRROR;
    } else {
      mat.shadeType = LAMBERTIAN;
    }

    m_materialIndex[shaderDesc.name] = static_cast<int>(m_scene.materials.size());
    m_scene.materials.push_back(mat);
  }

  void addShape(const ShapeDesc &desc) override
  {
    if (desc.hasXForm) {
      warnOnce("shapes with transforms");
      return;
    }

    int material = findMaterial(desc.shaderNameReference);

    if (desc.type == "sphere") {
      m_scene.sphereCenters.push_back(toFloat3(desc.center));
      m_scene.sphereRadii.push_back(desc.radius);
      m_scene.sphereMaterial.push_back(material);
    } else if (desc.type == "triangle") {
      m_scene.triVertices.push_back(toFloat3(desc.v0));
      m_scene.triVertices.push_back(toFloat3(desc.v1));
      m_scene.triVertices.push_back(toFloat3(desc.v2));
      m_scene.triMaterial.push_back(material);
    } else {
      warnOnce(desc.type + " shapes");
    }
  }

  void addTexture(const std::string &type, const std::string &name, const std::string &sourceFile) override
  {
    warnOnce("textures");
  }

private:
  SceneData &m_scene;
  std::unordered_map<std::string, int> m_materialIndex;
  bool m_hasCamera = false;
  std::set<std::string> m_warned;

  // Print each unsupported feature only once
  void warnOnce(const std::string &what)
  {
    if (m_warned.insert(what).second) {
      std::cerr << "Warning: " << what << " not supported, skipping" << std::endl;
    }
  }

  static float3 toFloat3(const vec &v) { return { v.x, v.y, v.z }; }

  // Shader name to material index (0 = default)
  int findMaterial(const std::string &name)
  {
    auto it = m_materialIndex.find(name);
    if (it == m_materialIndex.end()) {
      std::cerr << "Warning: shader " << name << " not found, using default" << std::endl;
      return 0;
    }
    return it->second;
  }
};
