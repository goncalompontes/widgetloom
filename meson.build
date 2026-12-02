project(
  'widgetloom',
  'cpp',
  meson_version : '>=1.3.0',
  default_options : ['cpp_std=c++23', 'warning_level=2'],
)

cpp = meson.get_compiler('cpp')
public_inc = include_directories('src')
subdir('third_party/widgetloom_imgui')
subdir('third_party/subspace')

widgetloom_lib = static_library(
  'widgetloom',
  files(
    'src/widgetloom/animation.cpp',
    'src/widgetloom/context.cpp',
    'src/widgetloom/panels.cpp',
    'src/widgetloom/response.cpp',
    'src/widgetloom/rich_text.cpp',
    'src/widgetloom/style.cpp',
    'src/widgetloom/ui.cpp',
  ),
  include_directories : [public_inc, imgui_internal_inc],
  dependencies : [imgui_fork_dep, subspace_dep],
)
widgetloom_dep = declare_dependency(
  link_with : widgetloom_lib,
  include_directories : public_inc,
  dependencies : [imgui_fork_dep, subspace_dep],
)
meson.override_dependency('widgetloom', widgetloom_dep)

if host_machine.system() == 'windows'
  widgetloom_win32_dx11_dep = declare_dependency(
    dependencies : [widgetloom_dep, imgui_win32_dx11_dep],
  )
  meson.override_dependency('widgetloom_win32_dx11', widgetloom_win32_dx11_dep)
endif

if not meson.is_subproject()
  test('core', executable('widgetloom_core_test', 'tests/core.cpp',
    include_directories : imgui_internal_inc, dependencies : widgetloom_dep))
  test('features', executable('widgetloom_features_test', 'tests/features.cpp',
    include_directories : imgui_internal_inc, dependencies : widgetloom_dep))
  if get_option('coexistence_test')
    stock_imgui_dep = dependency('imgui_upstream', fallback : 'imgui_upstream')
    test('coexistence', executable('widgetloom_coexistence_test', 'tests/coexistence.cpp',
      dependencies : [widgetloom_dep, stock_imgui_dep]))
  endif
endif
