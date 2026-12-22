set(DEPS "C:/code/thirdParty" CACHE PATH "External source trees")
set(TEX "${DEPS}/MicroTeX-master" CACHE PATH "MicroTeX root")
set(TS "${DEPS}/tree-sitter-master" CACHE PATH "Tree-sitter root")
file(GLOB_RECURSE tex_sources "${TEX}/src/*.cpp")
list(FILTER tex_sources EXCLUDE REGEX "/(platform|samples)/")
add_library(microtex STATIC ${tex_sources} "${TEX}/src/platform/qt/graphic_qt.cpp")
target_include_directories(microtex PUBLIC "${TEX}/src" PRIVATE src/xml)
target_compile_definitions(microtex PUBLIC BUILD_QT PRIVATE QT_NO_KEYWORDS)
target_link_libraries(microtex PUBLIC Qt6::Gui)
set_target_properties(microtex PROPERTIES CXX_STANDARD 17)
file(COPY "${TEX}/res" DESTINATION "${CMAKE_BINARY_DIR}")
add_library(sitter STATIC "${TS}/lib/src/lib.c")
set_target_properties(sitter PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
target_include_directories(sitter PUBLIC "${TS}/lib/include" PRIVATE "${TS}/lib/src")
set(bridge "${CMAKE_CURRENT_SOURCE_DIR}/bridge")
set(lib "${CMAKE_BINARY_DIR}/camellia_diagram.dll")
set(implib "${lib}")
if(MSVC)
    set(implib "${CMAKE_BINARY_DIR}/cargo/release/camellia_diagram.dll.lib")
endif()
add_custom_command(OUTPUT "${lib}"
    BYPRODUCTS "${CMAKE_BINARY_DIR}/cargo/release/camellia_diagram.dll.lib"
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/tools/dev.cmd" cargo build --locked --offline --manifest-path "${bridge}/Cargo.toml" --release --target-dir "${CMAKE_BINARY_DIR}/cargo"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/cargo/release/camellia_diagram.dll" "${lib}"
    DEPENDS bridge/Cargo.toml bridge/Cargo.lock bridge/src/lib.rs VERBATIM)
add_custom_target(build_diagram DEPENDS "${lib}")
add_library(diagram SHARED IMPORTED)
set_target_properties(diagram PROPERTIES IMPORTED_IMPLIB "${implib}" IMPORTED_LOCATION "${lib}")
add_dependencies(diagram build_diagram)
# Recompile the Windows icon groups when only their artwork changes.
set_property(SOURCE resource/camellia.rc APPEND PROPERTY OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/resource/camellia.ico"
    "${CMAKE_CURRENT_SOURCE_DIR}/resource/camellia-file.ico")
add_executable(diagram_probe tests/diagram.cpp)
target_link_libraries(diagram_probe PRIVATE diagram Qt6::Svg)
add_test(NAME diagram.embed COMMAND diagram_probe)
enable_language(RC)
add_executable(camelliaRender src/render.cpp resource/camellia.rc)
target_link_libraries(camelliaRender PRIVATE microtex diagram Qt6::Svg)
target_compile_definitions(camelliaRender PRIVATE QT_NO_KEYWORDS)
add_test(NAME rendering.pixels COMMAND camelliaRender --probe)
target_sources(sitter PRIVATE grammar/cpp/parser.c grammar/python/parser.c grammar/javascript/parser.c)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)
add_library(editor STATIC src/inline_paint.cpp src/file_actions.cpp src/table_edit.cpp src/editor.cpp src/window.cpp src/outline.cpp src/media.cpp)
target_sources(editor PUBLIC FILE_SET CXX_MODULES FILES
    src/ui.ixx
    src/app_resources.ixx
    src/appearance.ixx
    src/backdrop.ixx
    src/caption.ixx
    src/editor.ixx
    src/editing.ixx
    src/files_view.ixx
    src/font_choice.ixx
    src/highlight.ixx
    src/html_fragment.ixx
    src/inline_styles.ixx
    src/outline.ixx
    src/path_choices.ixx
    src/popup_glass.ixx
    src/preferences.ixx
    src/reading.ixx
    src/scrollbar.ixx
    src/search.ixx
    src/settings_nav.ixx
    src/switch.ixx
    src/tex_choices.ixx
    src/tex_marks.ixx
    src/theme.ixx
    src/toolbar.ixx
    src/ui_font.ixx
    src/window.ixx
)
find_package(Qt6 REQUIRED COMPONENTS Network)
target_link_libraries(editor PUBLIC document sitter Qt6::Widgets Qt6::Network Qt6::Svg)
get_target_property(qmake_exe Qt6::qmake IMPORTED_LOCATION)
get_filename_component(qt_bin "${qmake_exe}" DIRECTORY)
configure_file("${qt_bin}/../translations/qtbase_zh_CN.qm" "${CMAKE_BINARY_DIR}/qtbase_zh_CN.qm" COPYONLY)
find_package(Qt6 REQUIRED COMPONENTS Qml)
add_executable(camelliaScript src/script.cpp)
target_link_libraries(camelliaScript PRIVATE Qt6::Qml)
add_executable(camelliaMd WIN32 src/main.cpp resource/camellia.rc)
target_link_libraries(camelliaMd PRIVATE editor)
add_dependencies(camelliaMd camelliaRender camelliaScript)

file(COPY examples DESTINATION "${CMAKE_BINARY_DIR}")
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(gui_tests tests/gui.cpp resource/camellia.rc)
    target_link_libraries(gui_tests PRIVATE editor Qt6::Test)
    add_dependencies(gui_tests camelliaRender camelliaScript)
    add_test(NAME editor.v020 COMMAND gui_tests --v020)
    add_test(NAME editor.native-code COMMAND gui_tests --native-code)
    add_test(NAME editor.code COMMAND gui_tests -platform offscreen --code)
    add_test(NAME editor.breaks COMMAND gui_tests --breaks)
    add_test(NAME editor.navigation COMMAND gui_tests --navigation)
    add_test(NAME editor.projection COMMAND gui_tests --projection)
    add_test(NAME editor.information COMMAND gui_tests --information)
    add_test(NAME editor.start COMMAND gui_tests --start)
    add_test(NAME editor.controls COMMAND gui_tests --controls)
    add_test(NAME editor.writing COMMAND gui_tests --writing)
    add_test(NAME editor.fontmath COMMAND gui_tests --fontmath)
    add_test(NAME editor.caption COMMAND gui_tests --caption)
    add_test(NAME editor.preferences COMMAND gui_tests --preferences)
    add_test(NAME editor.appearance COMMAND gui_tests --appearance)
    add_test(NAME editor.preedit COMMAND gui_tests --preedit)
    add_test(NAME editor.resize COMMAND gui_tests --resize)
    add_test(NAME editor.ultrawide COMMAND gui_tests -platform offscreen --resize)
    add_test(NAME editor.style COMMAND gui_tests --style)
    add_test(NAME editor.typography COMMAND gui_tests --dpi)
    add_test(NAME editor.integration COMMAND gui_tests examples/sample.md)
    set_tests_properties(editor.integration PROPERTIES TIMEOUT 50)
endif()
