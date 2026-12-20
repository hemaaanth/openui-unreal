add_executable(openui-term main.cpp renderer.cpp keyboard.cpp)
target_link_libraries(openui-term PRIVATE openui::core)
target_compile_features(openui-term PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(openui-term PRIVATE /W4 /utf-8)
else()
  target_compile_options(openui-term PRIVATE -Wall -Wextra)
endif()

if(OPENUI_BUILD_TESTS)
  foreach(source IN ITEMS file stdin)
    add_test(NAME terminal.hero_${source}
      COMMAND "${CMAKE_COMMAND}"
        "-DTERMINAL=$<TARGET_FILE:openui-term>"
        "-DSHARED=${CMAKE_CURRENT_SOURCE_DIR}/../shared"
        "-DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/tests/hero.txt"
        "-DSOURCE=${source}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_hero.cmake")
  endforeach()
endif()
