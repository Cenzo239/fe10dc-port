# cmake -DROOT=... -DOUT=... [-DGIT=...] -P build_id.cmake: the commit being built, for every build
# (CMakeLists.txt, target fe10_build_id). OUT is only written when it changes. "+": changed files.
set(ID "")
if(GIT)
  execute_process(COMMAND ${GIT} -c safe.directory=* rev-parse --short=8 HEAD WORKING_DIRECTORY ${ROOT}
                  OUTPUT_VARIABLE ID OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
  if(ID)
    execute_process(COMMAND ${GIT} -c safe.directory=* status --porcelain --untracked-files=no -- port src include
                    WORKING_DIRECTORY ${ROOT} OUTPUT_VARIABLE CHANGED ERROR_QUIET)
    if(CHANGED)
      string(APPEND ID "+")
    endif()
  endif()
endif()
if(NOT ID)
  set(ID "unknown")
endif()
file(CONFIGURE OUTPUT ${OUT} CONTENT "#define FE10_BUILD_ID \"@ID@\"\n" @ONLY)
