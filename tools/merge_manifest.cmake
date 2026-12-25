# Concatenate the per-plug-in manifests into the bundle's single manifest.
# Turtle allows a prefix to be re-declared, and all files use the same
# prefixes, so a plain concatenation is a valid bundle manifest.
if(NOT DEFINED IN1 OR NOT DEFINED IN2 OR NOT DEFINED OUT)
  message(FATAL_ERROR "merge_manifest.cmake needs IN1, IN2, IN3 (optional) and OUT")
endif()
file(READ "${IN1}" merged)
file(READ "${IN2}" second)
set(merged "${merged}\n${second}")
if(DEFINED IN3)
  file(READ "${IN3}" third)
  set(merged "${merged}\n${third}")
endif()
file(WRITE "${OUT}" "${merged}")
