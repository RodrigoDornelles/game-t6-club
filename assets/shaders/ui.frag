#ifdef GL_ES
precision mediump float;
#endif
uniform sampler2D uTexture;
// 1 while uTexture is the single-channel atlas, whose colour reads as black; 0 for an RGBA image.
uniform float uAlphaOnly;
varying vec4 vColor;
varying vec2 vUv;
// xy: offset from the nearest corner arc's centre, folded into the positive quadrant; z: corner radius; w: half the outline width.
varying vec4 vShape;
varying float vSoftness;
void main() {
#ifdef FLAT
    gl_FragColor = vColor;
#else
    vec2 corner = vShape.xy;
    vec2 outside = max(corner, 0.0);
    float reach = max(outside.x, outside.y);
    // Squaring a real pixel distance overflows Mali-400's fp16 past ~180 px, so the length is taken on the normalised vector.
    float distance = reach * length(outside / max(reach, 0.0001)) + min(max(corner.x, corner.y), 0.0) - vShape.z;
    distance = mix(distance, abs(distance + vShape.w) - vShape.w, step(0.001, vShape.w));
    float coverage = clamp(0.5 - distance * vSoftness, 0.0, 1.0);
    // vUv goes to the sampler untouched: Mali-400 then fetches at full precision instead of fp16.
    vec4 texel = texture2D(uTexture, vUv);
    gl_FragColor = vColor * vec4(max(texel.rgb, vec3(uAlphaOnly)), texel.a * coverage * coverage * (3.0 - 2.0 * coverage));
#endif
}
