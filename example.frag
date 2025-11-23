#version 300 es

precision highp float;

#define left_top_corner() float(corner_radii[0])
#define right_top_corner() float(corner_radii[1])
#define right_bottom_corner() float(corner_radii[2])
#define left_bottom_corner() float(corner_radii[3])


in vec2 v_texcoord;
uniform sampler2D tex;
uniform vec2 target_offset;
uniform vec2 target_size;
uniform vec2 source_pixel_size;
uniform ivec4 corner_radii;
out vec4 fragColor;

const float noise = 0.05;

vec4 blur13(sampler2D image, vec2 uv, vec2 resolution, vec2 direction) {
    vec4 color = vec4(0.0);
    vec2 off1 = vec2(1.411764705882353) * direction;
    vec2 off2 = vec2(3.2941176470588234) * direction;
    vec2 off3 = vec2(5.176470588235294) * direction;
    color += texture2D(image, uv) * 0.1964825501511404;
    color += texture2D(image, uv + (off1 / resolution)) * 0.2969069646728344;
    color += texture2D(image, uv - (off1 / resolution)) * 0.2969069646728344;
    color += texture2D(image, uv + (off2 / resolution)) * 0.09447039785044732;
    color += texture2D(image, uv - (off2 / resolution)) * 0.09447039785044732;
    color += texture2D(image, uv + (off3 / resolution)) * 0.010381362401148057;
    color += texture2D(image, uv - (off3 / resolution)) * 0.010381362401148057;
    return color;
}

float noiseAmount(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 1689.1984);
    p3 += dot(p3, p3.yzx + 33.33);
    float hash = fract((p3.x + p3.y) * p3.z);
    return (mod(hash, 1.0) - 0.5) * noise;
};

void main() {
    vec2 normal = (v_texcoord - target_offset) / target_size;

    vec2 from_center = (normal - 0.5) * 2.0;
    vec2 lol = sin(from_center);
    vec4 v_blur = blur13(tex,  ((lol / 2.0) + 0.5) * target_size + target_offset, source_pixel_size, vec2(0, 1));
    vec4 h_blur = blur13(tex,  ((lol / 2.0) + 0.5) * target_size + target_offset, source_pixel_size, vec2(1, 0));

    fragColor = mix(h_blur, v_blur, 0.5);
    fragColor = mix(fragColor, vec4(0, 71.0 / 255.0, 171.0 / 255.0, 0), 0.2);
    fragColor.xyz += noiseAmount(v_texcoord);
    fragColor = mix(fragColor, vec4(0, 0, 0, 1), 0.5);
}