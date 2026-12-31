# The DevEco NDK ships Clang 15 without a C++ module dependency scanner.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
find_package(Qt6 6.12 REQUIRED COMPONENTS Widgets GuiPrivate)
qt_standard_project_setup()
qt_add_executable(camelliaMd harmony/main.cpp harmony/themefont.cpp)
target_link_libraries(camelliaMd PRIVATE Qt6::GuiPrivate)
include(harmony/editor.cmake)
include(harmony/render.cmake)
find_package(Qt6 REQUIRED COMPONENTS Qml)
if(CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    add_library(camelliaBack SHARED harmony/back.cpp)
    target_link_libraries(camelliaBack PRIVATE ace_napi.z)
    target_link_libraries(camelliaMd PRIVATE camelliaBack)
    add_library(camelliaScript SHARED src/script.cpp)
    target_include_directories(camelliaScript PRIVATE harmony)
    target_compile_definitions(camelliaScript PRIVATE CAM_OHOS)
    target_sources(cam_editor PRIVATE harmony/child.cpp)
    target_link_libraries(cam_editor PRIVATE child_process)
else()
    add_executable(camelliaScript src/script.cpp)
endif()
target_link_libraries(camelliaScript PRIVATE Qt6::Core Qt6::Qml)
add_dependencies(camelliaMd camelliaScript)
target_include_directories(camelliaMd PRIVATE src third_party/md4c)
target_link_libraries(camelliaMd PRIVATE Qt6::Widgets)
camellia_app_version(camelliaMd)
qt_add_resources(camelliaMd mobile_assets PREFIX "/" FILES harmony/privacy-zh.txt harmony/privacy-en.txt resource/camellia.png prompt/markdown_tutorial.md)
get_target_property(qmake Qt6::qmake IMPORTED_LOCATION)
get_filename_component(qt_bin "${qmake}" DIRECTORY)
get_filename_component(qt_root "${qt_bin}" DIRECTORY)
qt_add_resources(camelliaMd translations PREFIX "/translations" BASE "${qt_root}/translations"
    FILES "${qt_root}/translations/qtbase_zh_CN.qm" "${qt_root}/translations/qtbase_zh_TW.qm"
          "${qt_root}/translations/qtbase_ja.qm")
if(NOT CMAKE_SYSTEM_NAME STREQUAL "OHOS")
    enable_testing()
    target_compile_definitions(camelliaMd PRIVATE CAM_MOBILE_TEST)
    add_test(NAME mobile.themefont COMMAND camelliaMd --test-theme)
    set_tests_properties(mobile.themefont PROPERTIES ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    add_test(NAME harmony.desktop COMMAND camelliaMd -platform offscreen --desktop --test)
    add_test(NAME tablet.editor COMMAND camelliaMd -platform offscreen --tablet --test)
    set_tests_properties(tablet.editor PROPERTIES ENVIRONMENT "QT_SCALE_FACTOR=2")
    add_test(NAME mobile.editor COMMAND camelliaMd -platform offscreen --test)
    return()
endif()
target_compile_definitions(camelliaMd PRIVATE CAM_OHOS)
target_link_libraries(camelliaMd PRIVATE ohfileuri deviceinfo_ndk.z native_drawing)
set(CAM_OHOS_SDK "6.0.2(22)" CACHE STRING "HarmonyOS API version for the local SDK")
math(EXPR version_code "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
set_target_properties(camelliaMd PROPERTIES
    QT_HARMONYOS_APP_BUNDLE_NAME "com.yukigamau.camelliamd"
    QT_HARMONYOS_APP_NAME "camelliaMd"
    QT_HARMONYOS_APP_LABEL "camelliaMd"
    QT_HARMONYOS_APP_VENDOR "yukigamau"
    QT_HARMONYOS_APP_VERSION_CODE "${version_code}"
    QT_HARMONYOS_APP_VERSION_NAME "${PROJECT_VERSION}"
    QT_HARMONYOS_APP_ICON "${CMAKE_SOURCE_DIR}/resource/camellia.png"
    QT_HARMONYOS_MODULE_DEVICE_TYPES "phone;tablet;2in1"
    QT_HARMONYOS_COMPATIBLE_SDK_VERSION "${CAM_OHOS_SDK}"
)
