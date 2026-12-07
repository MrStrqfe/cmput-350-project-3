#version 120

// Shadow creatures crumbling in light. gl_Color.a is how intact the creature is
// (1 = whole, 0 = gone), not its transparency. Each small block of texels gets a
// random value: blocks above the intactness are cut out, and a thin band just
// below it glows in gl_Color.rgb (orange, or white in a flare) like burning paper.
// The rest is near-black purple.

uniform sampler2D texture;

// Cheap random number from 0 to 1 for a grid cell
float hash(vec2 cell) {
    return fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    vec4 tex = texture2D(texture, gl_TexCoord[0].xy);
    float intact = gl_Color.a;
    float n = hash(floor(gl_TexCoord[0].xy * 512.0));

    if (n > intact) {
        discard;
    }
    if (intact < 1.0 && n > intact - 0.08) {
        gl_FragColor = vec4(gl_Color.rgb, tex.a);   // glowing edge
        return;
    }
    gl_FragColor = vec4(tex.rgb * 0.15 + vec3(0.04, 0.0, 0.07), tex.a);
}