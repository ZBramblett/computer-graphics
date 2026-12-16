# Nvidia Optix Raytracer

**Quick build instructions**
To build this you still need to do everything you would before, like setting up buildvcpkg and cmake.
Furthermore, to run this code you will need an NVidia graphics card with up to date drivers and the Optix SDK installed. 
You will probably also need to update file paths to your SDK via the cmakelist inside the optix folder. 

To run on linux I need to use: __NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia ./buildVCPkg/Optix/OptixRayTracer scenes/sceneData-main/scenes_A/scene
for it to actually run on my graphics card, I assume anyone else will as well.

Side note, this only is working on linux right now. 

### How to control everything
```
Forward  = W
Left     = A
Backward = S
Right    = D

Up       = SPACE
Down     = CTRL
```
