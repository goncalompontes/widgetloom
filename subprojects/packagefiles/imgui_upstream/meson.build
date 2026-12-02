project('imgui_upstream', 'cpp', version : '1.91.5')
imgui_lib = static_library('widgetloom_test_imgui_upstream',
  files('imgui.cpp', 'imgui_draw.cpp', 'imgui_tables.cpp', 'imgui_widgets.cpp'),
  override_options : ['warning_level=0', 'werror=false'],
)
meson.override_dependency('imgui_upstream', declare_dependency(
  link_with : imgui_lib,
  include_directories : include_directories('.'),
))
