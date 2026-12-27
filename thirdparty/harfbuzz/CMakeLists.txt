# HarfBuzz: the shapes and the places of the letters of right-to-left text. Only the files
# src/harfbuzz.cc needs are kept (the list of the compiler, -M), see thirdparty/README.txt.
#   HB_LEAN    leaves out what the engine does not use (names, drawing, colour, math)
#   HB_NO_MT   the engine uses it from one thread; KOReader turns the atomic operations off for
#              PocketBook, they failed on some ARM processors
#   HB_NO_PRAGMA_GCC_DIAGNOSTIC_ERROR   gcc 4.8 takes correct code for errors
add_library(harfbuzz STATIC src/harfbuzz.cc)
target_include_directories(harfbuzz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(harfbuzz PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/freetype/include)
target_compile_definitions(harfbuzz PRIVATE NDEBUG HAVE_FREETYPE=1 HB_LEAN HB_NO_MT
  HB_NO_PRAGMA_GCC_DIAGNOSTIC_ERROR)
set_target_properties(harfbuzz PROPERTIES COMPILE_FLAGS
  "-std=gnu++11 -w -Os -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-strict-aliasing -ffunction-sections -fdata-sections")
