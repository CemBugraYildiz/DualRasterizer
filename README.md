The project: 
- is written in C++ using the provided framework and setup created with CMake. 
- contains the following features: 
- triangle and triangle mesh rasterization, using inside-outside test for software variant. 
- screen space bounding box optimization for software variant. 
- early NDC culling using [-1, 1] for X and Y axis, and [0, 1] for Z axis, for software variant. 
- triangle culling with adjustable cull mode (front-face, back-face or no culling), in both 
software and hardware. 
- barycentric coordinates generation in software variant. 
- depth buffering in both software and hardware variant. 
- texture support for both software and hardware variant. 
- non-physically based materials using Lambert Diffuse BRDF and Phong Specular BRDF, 
for both variants. 
- normal mapping support for both variants. 
- transparency support for both variants (this was only for hardware during the first take 
but now is required for both). 
- interactive perspective camera using the controls defined later in this document for 
both variants.
