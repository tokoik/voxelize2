#version 120

uniform sampler2DShadow yzxn, yzxp, zxyn, zxyp, xyzn;
varying vec3 position;

void main(void)
{
  gl_FragColor = shadow2D(yzxn, position.yzx)
               * shadow2D(yzxp, position.yzx)
               * shadow2D(zxyn, position.zxy)
               * shadow2D(zxyp, position.zxy)
               * shadow2D(xyzn, position);
}
