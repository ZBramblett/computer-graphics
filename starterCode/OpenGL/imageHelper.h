#pragma once

#include <iostream>
#include <string>
#include <vector>

#include "png++/png.hpp"

class ImageHelper
{
public:
  void loadImage(const std::string& fileName)
  {
    std::cout << "Reading texture map data from file: " << fileName << std::endl;
    png::image<png::rgb_pixel> texPNGImage;
    texPNGImage.read(fileName);

    pngWidth = texPNGImage.get_width();
    pngHeight = texPNGImage.get_height();

    texData.resize(pngHeight * pngWidth * 3);

    size_t idx = 0;
    for (int row = 0; row < pngHeight; ++row) {
      for (int col = 0; col < pngWidth; ++col) {
        png::rgb_pixel pixel = texPNGImage[pngHeight - row - 1][col];// <-- notice the flip of height!!!
        texData[idx++] = pixel.red / 255.0f;
        texData[idx++] = pixel.green / 255.0f;
        texData[idx++] = pixel.blue / 255.0f;
      }
    }
  }

  int pngWidth = 0;
  int pngHeight = 0;
  std::vector<float> texData;
};
