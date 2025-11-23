project(
  'scenefx-live-blur',
  'c',
  meson_version : '>= 1.3.0',
  version : '0.1',
  default_options : ['warning_level=3'],
)

add_project_arguments([
  '-DWLR_USE_UNSTABLE'
], language: 'c')

subproject('scenefx')

scenefx = dependency('scenefx-0.4', fallback: ['scenefx'])

dependencies = [
    scenefx
]

lib = shared_library(
  'scenefx-live-blur',
  'scenefx_live_blur.c',
  dependencies : dependencies,
  name_prefix: '',
  install : true,
)
