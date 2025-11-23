#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <wlr/util/log.h>
#include <GLES2/gl2.h>
#include <sys/stat.h>

#include "render/fx_renderer/fx_renderer.h"
#include "scenefx/render/pass.h"
#include "scenefx/render/fx_renderer/fx_blur.h"

#define PROJECT_NAME "scenefx-live-blur"

struct live_data {
    struct fx_blur_plugin_base_shader base;
    GLint source_pixel_size;
    GLint target_size;
    GLint target_offset;
    GLint corner_radii;

    struct timespec last_changed;
    struct timespec next_check;
    GLint client_version;
    char *id;
};

static bool live_init(GLint client_version, char *id, void **user_data) {
    struct live_data *data = malloc(sizeof(struct live_data));
    if (!data) {
        return false;
    }

    data->base.program = 0;
    data->last_changed = (struct timespec){.tv_nsec = 0, .tv_sec = 0};
    data->next_check = (struct timespec){.tv_nsec = 0, .tv_sec = 0};
    data->id = id;
    data->client_version = client_version;
    *user_data = data;

    return true;
}

static int live_get_expansion(struct fx_gles_render_pass * pass, struct fx_render_blur_pass_options * opts, void *data) {
    return 6;
}

static bool reload_shader(struct timespec now, struct live_data * data) {
    if (now.tv_sec < data->next_check.tv_sec || (now.tv_sec == data->next_check.tv_sec && now.tv_nsec < data->next_check.tv_nsec)) {
        return data->base.program > 0;
    }

    data->next_check.tv_sec = now.tv_sec + 2;
    int fd = open(data->id, O_RDONLY);
    if (!fd)  {
        return data->base.program > 0;
    }

    struct stat stat;
    if (fstat(fd, &stat) < 0) {
        return data->base.program > 0;
    }

    if (data->last_changed.tv_sec > stat.st_ctim.tv_sec || (data->last_changed.tv_sec == stat.st_ctim.tv_sec && data->last_changed.tv_nsec > stat.st_ctim.tv_nsec)) {
        return data->base.program > 0;
    }

    int cap = 4096;
    char *buf = malloc(cap);
    if (buf == NULL) {
        goto cleanup;
    }

    int written = 0;
    ssize_t last_len = 0;
    bool has_error = false;
    while ((last_len = read(fd, &buf[written], (cap - written) - 1)) != 0) {
        if (last_len < 0) {
            has_error = true;
            break;
        }

        cap += 4096;
        char *newbuf = realloc(buf, cap);
        if (!newbuf) {
            goto cleanup;
        }
        buf = newbuf;
        written += last_len;
    }

    buf[written] = '\0';

    if (has_error) {
        goto cleanup;
    }


    struct fx_blur_plugin_base_shader base;
    bool success = fx_link_blur_plugin_base_shader_program(&base, buf, data->client_version);
    if (!success) {
        goto cleanup;
    }

    glDeleteProgram(data->base.program);
    data->base = base;
    data->corner_radii = glGetUniformLocation(base.program, "corner_radii");
    data->source_pixel_size = glGetUniformLocation(base.program, "source_pixel_size");
    data->target_offset = glGetUniformLocation(base.program, "target_offset");
    data->target_size = glGetUniformLocation(base.program, "target_size");
cleanup:
    data->last_changed = stat.st_ctim;
    close(fd);
    if (buf) free(buf);
    return data->base.program > 0;
}

static bool live_prepare(pixman_region32_t*,struct fx_gles_render_pass *pass, struct fx_render_blur_pass_options *, void *user_data) {
    struct live_data *data = user_data;
    struct timespec now;
    timespec_get(&now, TIME_UTC);

    if (!reload_shader(now, data)) {
        return false;
    }

    return true;
}

static void live_execute(pixman_region32_t* damage, struct wlr_box* box,
                           struct fx_gles_render_pass* pass,
                           struct fx_render_blur_pass_options* fx_options,
                           void* data)
{
    fx_options->tex_options.base.clip = damage;

    struct fx_render_texture_options* tex_options = &fx_options->tex_options;
    struct wlr_render_texture_options* options = &tex_options->base;
    struct fx_texture* texture = fx_get_texture(options->texture);

    struct live_data *shader = data;

    struct wlr_box dst_box;
    struct wlr_fbox src_fbox;
    wlr_render_texture_options_get_src_box(options, &src_fbox);
    wlr_render_texture_options_get_dst_box(options, &dst_box);

    src_fbox.x /= options->texture->width;
    src_fbox.y /= options->texture->height;
    src_fbox.width /= options->texture->width;
    src_fbox.height /= options->texture->height;

    glDisable(GL_BLEND);
    glDisable(GL_STENCIL_TEST);

    glUseProgram(shader->base.program);

    glActiveTexture(GL_TEXTURE0);

    GLuint tex_target = fx_texture_get_target(texture);
    GLuint tex_tex = fx_texture_get_texture(texture);

    glBindTexture(tex_target, tex_tex);

    switch (options->filter_mode)
    {
    case WLR_SCALE_FILTER_BILINEAR:
        glTexParameteri(tex_target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(tex_target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        break;
    case WLR_SCALE_FILTER_NEAREST:
        abort();
    }

    glUniform1i(shader->base.tex, 0);

    glUniform2f(shader->target_size, (float)box->width / options->texture->width, (float)box->height / options->texture->height);
    glUniform2f(shader->target_offset, (float)box->x / options->texture->width, (float)box->y / options->texture->height);
    glUniform2f(shader->source_pixel_size, options->texture->width,
                options->texture->height);
    glUniform4i(shader->corner_radii,
        (fx_options->corners & CORNER_LOCATION_TOP_LEFT) ? fx_options->corner_radius : 0,
        (fx_options->corners & CORNER_LOCATION_TOP_RIGHT) ? fx_options->corner_radius : 0,
        (fx_options->corners & CORNER_LOCATION_BOTTOM_RIGHT) ? fx_options->corner_radius : 0,
        (fx_options->corners & CORNER_LOCATION_BOTTOM_LEFT) ? fx_options->corner_radius : 0
    );

    fx_set_proj_matrix(shader->base.proj, pass->projection_matrix, &dst_box);
    fx_set_tex_matrix(shader->base.tex_proj, options->transform, &src_fbox);

    fx_render(&dst_box, options->clip, shader->base.pos_attrib);

    glBindTexture(tex_target, 0);

    wlr_texture_destroy(options->texture);
}

static bool live_supports_optimized_blur(void*data) {
    return false;
}

static const struct fx_blur_impl live = {
    .name = "<live>",
    .init = live_init,
    .get_expansion = live_get_expansion,
    .prepare = live_prepare,
    .execute = live_execute,
    .supports_optimized_blur = live_supports_optimized_blur,
};

const struct fx_blur_impl *fx_blur_by_id(char *id) {
    int fd = open(id, O_RDONLY);
    if (!fd) {
        wlr_log(WLR_ERROR, "Failed to open fragment shader: %s", id);
        return NULL;
    }
    close(fd);

    return &live;
}