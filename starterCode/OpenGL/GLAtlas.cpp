#include "GLAtlas.h"

GLAtlas::GLAtlas()
{
  // clang-format off
  std::vector<float> vertices{
  // x     y     z     nx    ny    nz    u     v
  // front face (+z), BL quadrant
  -1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,   // p0
   1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f, 0.0f,   // p1
   1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f, 0.5f,   // p2
  -1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,   // p0
   1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f, 0.5f,   // p2
  -1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.5f,   // p3

  // right face (+x), BR quadrant
   1.0f,-1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f,   // p0
   1.0f,-1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f,   // p1
   1.0f, 1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f,   // p2
   1.0f,-1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f,   // p0
   1.0f, 1.0f,-1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.5f,   // p2
   1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.5f,   // p3
  };
  // clang-format on

  uploadVertices(vertices);
}
