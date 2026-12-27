# FriBidi: the order of the letters in lines with right-to-left text (Unicode Bidirectional
# Algorithm). Built from the list of its files: its configure script and the conversion of old
# character sets are not needed, lib/fribidi-config.h is filled in by hand.
add_library(fribidi STATIC
  lib/fribidi.c
  lib/fribidi-arabic.c
  lib/fribidi-bidi.c
  lib/fribidi-bidi-types.c
  lib/fribidi-brackets.c
  lib/fribidi-joining.c
  lib/fribidi-joining-types.c
  lib/fribidi-mirroring.c
  lib/fribidi-run.c
  lib/fribidi-shape.c)
target_include_directories(fribidi PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/lib)
target_compile_definitions(fribidi PRIVATE HAVE_STDLIB_H=1 HAVE_STRING_H=1 HAVE_MEMORY_H=1
  STDC_HEADERS=1 HAVE_STRINGIZE=1)
# the compiler of the reader takes C90 by default
set_target_properties(fribidi PROPERTIES COMPILE_FLAGS "-std=gnu99 -w")
