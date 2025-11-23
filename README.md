# scenefx Live Blur

An example of a scenefx blur plugin that can be dynamically loaded with [this PR](https://github.com/wlrfx/scenefx/pull/155)

the blur id correlates with the filepath to a fragment shader

the following variables are available:

```glsl
in vec2 v_texcoord;
uniform sampler2D tex;
uniform vec2 target_offset;
uniform vec2 target_size;
uniform vec2 source_pixel_size;
uniform ivec4 corner_radii;
out vec4 fragColor;
```

every 2 seconds it checks if the file ctime has changed, and if so reads the shader, compiles it and replaces the old one

Allowing you to live edit the shader

