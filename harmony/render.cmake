# Reuse the same Rust bridge, fonts and formula renderer as the desktop helpers.
set(TEX "${DEPS}/MicroTeX-master" CACHE PATH "MicroTeX root")
file(GLOB_RECURSE tex_sources "${TEX}/src/*.cpp")
list(FILTER tex_sources EXCLUDE REGEX "/(platform|samples)/")
add_library(cam_tex STATIC ${tex_sources} "${TEX}/src/platform/qt/graphic_qt.cpp" src/render.cpp)
target_include_directories(cam_tex PRIVATE "${TEX}/src" src/xml harmony)
target_compile_definitions(cam_tex PRIVATE BUILD_QT QT_NO_KEYWORDS CAM_HARMONY_UI)
target_link_libraries(cam_tex PRIVATE Qt6::Gui Qt6::Svg)
set_target_properties(cam_tex PROPERTIES CXX_STANDARD 17)
file(GLOB_RECURSE fonts CONFIGURE_DEPENDS "${TEX}/res/*")
qt_add_resources(camelliaMd tex_assets PREFIX "/tex" BASE "${TEX}/res" FILES ${fonts})
set(cargo_dir "${CMAKE_BINARY_DIR}/cargo")
set(rust_args --locked --manifest-path "${CMAKE_SOURCE_DIR}/bridge/Cargo.toml" --release --target-dir "${cargo_dir}")
set(rust_inputs bridge/src/lib.rs bridge/Cargo.lock bridge/Cargo.toml)
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    set(target aarch64-unknown-linux-ohos)
    set(notice_target --target ${target})
    set(lib "${cargo_dir}/${target}/release/libcamellia_diagram.a")
    set(rustenv "")
    set(local_root "${CMAKE_SOURCE_DIR}/out/rust-ohos")
    if(EXISTS "${local_root}/lib/rustlib/${target}/lib")
        list(APPEND rustenv "CARGO_TARGET_AARCH64_UNKNOWN_LINUX_OHOS_RUSTFLAGS=--sysroot=${local_root} -C relocation-model=pic")
    endif()
    if(EXISTS "${CMAKE_BINARY_DIR}/cargo-home/registry")
        list(APPEND rustenv "CARGO_HOME=${CMAKE_BINARY_DIR}/cargo-home")
    endif()
    add_custom_command(OUTPUT "${lib}" COMMAND "${CMAKE_COMMAND}" -E env ${rustenv}
        "${CMAKE_SOURCE_DIR}/tools/dev.cmd" cargo rustc --lib --crate-type staticlib --target ${target} ${rust_args}
        DEPENDS ${rust_inputs} VERBATIM)
else()
    set(lib "${cargo_dir}/release/camellia_diagram.dll.lib")
    add_custom_command(OUTPUT "${lib}" COMMAND "${CMAKE_SOURCE_DIR}/tools/dev.cmd" cargo build --offline ${rust_args}
        DEPENDS ${rust_inputs} VERBATIM)
    add_custom_command(TARGET camelliaMd POST_BUILD COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${cargo_dir}/release/camellia_diagram.dll" "$<TARGET_FILE_DIR:camelliaMd>")
    target_compile_options(cam_tex PRIVATE /utf-8 /bigobj)
endif()
add_custom_target(harmony_diagram DEPENDS "${lib}")
add_dependencies(camelliaMd harmony_diagram)
target_link_libraries(cam_editor PUBLIC cam_tex "${lib}")


get_target_property(host_qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(qt_install "${host_qmake}/../../../.." ABSOLUTE)
set(notices "${CMAKE_BINARY_DIR}/notices.txt")
add_custom_command(OUTPUT "${notices}"
    COMMAND "${CMAKE_COMMAND}" -E env ${rustenv} "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/harmony/licenses.py" "${notices}" "${TEX}" "${TS}" "${qt_install}" ${notice_target}
    DEPENDS harmony/licenses.py THIRD_PARTY_NOTICES.md LICENSE "${lib}" VERBATIM)
set_source_files_properties("${notices}" PROPERTIES GENERATED TRUE QT_RESOURCE_ALIAS "notices.txt")
qt_add_resources(camelliaMd notices PREFIX "/" FILES "${notices}")
