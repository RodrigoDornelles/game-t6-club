#ifdef GL_ES
precision mediump float;
#endif
// rgb is the shadow colour, a its darkest alpha at the centre.
uniform vec4 uTint;
varying vec2 vCorner;
void main() {
    float falloff = max(1.0 - dot(vCorner, vCorner), 0.0);
    gl_FragColor = vec4(uTint.rgb, uTint.a * falloff * falloff);
}
