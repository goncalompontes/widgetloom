subspace_inc = include_directories('.', 'fmt/include', is_system : true)
subspace_args = ['-DSUS_CHECK_INTEGER_OVERFLOW=1']
if cpp.get_id() == 'clang-cl'
  subspace_args += ['/D_CRT_USE_BUILTIN_OFFSETOF']
endif

subspace_lib = static_library('widgetloom_subspace',
  ['sus/assertions/panic.cc', 'sus/lib/lib.cc', 'fmt/src/format.cc'],
  include_directories : subspace_inc, cpp_args : subspace_args, install : false)
subspace_dep = declare_dependency(link_with : subspace_lib,
  include_directories : subspace_inc, compile_args : subspace_args)
