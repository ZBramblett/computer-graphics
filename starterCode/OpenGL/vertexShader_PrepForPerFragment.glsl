#version 330 core

layout(location=0) in vec3 in_Position;
layout(location=1) in vec3 in_Normal;
layout(location=2) in vec2 in_TexCoord;

uniform mat4 projMatrix;
uniform mat4 viewMatrix;
uniform mat4 modelMatrix;
uniform mat4 normalMatrix;

out vec4 normal;
out vec4 vertexWorldPos;
out vec2 texCoord;

void main(void)
{
  texCoord = in_TexCoord;
  normal = normalize(normalMatrix * vec4(in_Normal, 0.0));

  vertexWorldPos = modelMatrix * vec4(in_Position,1.0);

  gl_Position = projMatrix * viewMatrix * vertexWorldPos;
}

