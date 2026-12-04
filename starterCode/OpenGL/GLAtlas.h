#pragma once

#include "glm/glm.hpp"

#include "GLShape.h"

// two faces of a box in one VBO, each textured from a different quadrant of the atlas
class GLAtlas : public GLShape
{
public:
  // builds both faces and puts them on the gpu
  GLAtlas();
};
