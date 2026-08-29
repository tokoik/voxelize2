#version 120

varying vec3 position;

void main(void)
{
  gl_Position = ftransform();
  position = (gl_Position.xyz / gl_Position.w) * 0.5 + 0.5;
}
