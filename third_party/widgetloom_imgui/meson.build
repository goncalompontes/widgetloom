imgui_internal_inc = include_directories('.')
imgui_public_inc = include_directories('..')
imgui_fork_core = static_library('widgetloom_imgui_core',
  files('imgui.cpp', 'imgui_draw.cpp', 'imgui_tables.cpp', 'imgui_widgets.cpp'),
)
imgui_fork_dep = declare_dependency(
  link_with : imgui_fork_core,
  include_directories : imgui_public_inc,
)

if host_machine.system() == 'windows'
  win32_dx11_deps = []
  foreach name : ['d3d11', 'd3dcompiler', 'dwmapi', 'gdi32', 'imm32', 'user32']
    win32_dx11_deps += cpp.find_library(name)
  endforeach
  imgui_win32_dx11 = static_library('widgetloom_imgui_win32_dx11',
    files('backends/imgui_impl_win32.cpp', 'backends/imgui_impl_dx11.cpp'),
    dependencies : [imgui_fork_dep] + win32_dx11_deps,
  )
  imgui_win32_dx11_dep = declare_dependency(
    link_with : imgui_win32_dx11,
    dependencies : [imgui_fork_dep] + win32_dx11_deps,
  )
endif
