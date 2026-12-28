cmake_minimum_required(VERSION 3.28)
project(ObsLearningLab LANGUAGES CXX)

# 独立教学目标，只读主工程已经准备好的库和无 OBS 依赖的 UI 组件。
set(repo "$ENV{HOME}/Desktop/xbotgo_rep/gitconsole/falconm-obs-pure-origin" CACHE PATH "XBotGo OBS repository")
set(qt_root "${repo}/.deps/obs-deps-qt6-2026-07-15-universal" CACHE PATH "Qt 6 prefix")
set(ff_root "${repo}/.deps/obs-deps-2026-07-15-universal" CACHE PATH "FFmpeg 8 prefix")
list(PREPEND CMAKE_PREFIX_PATH "${qt_root}")
find_package(Qt6 6.9 REQUIRED COMPONENTS Widgets Multimedia)
set(kit "${repo}/plugins/xbotgo/frontend/ui-kit")
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOMOC_PATH_PREFIX ON)
qt_add_executable(
  ObsLearningLab
  MACOSX_BUNDLE
  src/main.cpp
  src/capture/Devices.cpp
  src/capture/Devices.hpp
  src/core/Engine.cpp
  src/core/Engine.hpp
  src/ui/Window.cpp
  src/ui/Window.hpp
  "${kit}/components/XButton.cpp"
  "${kit}/components/XInput.cpp"
  "${kit}/theme/XTheme.cpp"
)
target_compile_features(ObsLearningLab PRIVATE cxx_std_17)
set_source_files_properties("${kit}/theme/XTheme.cpp" PROPERTIES COMPILE_DEFINITIONS XBOTGO_UI_DEBUG)
target_compile_definitions(ObsLearningLab PRIVATE QT_ROOT="${qt_root}")
target_include_directories(ObsLearningLab PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${kit}/components" "${ff_root}/include")
target_link_libraries(ObsLearningLab PRIVATE Qt6::Widgets Qt6::Multimedia)

# 直接复用本仓库编译的 libobs 和同一版本的插件，避免把系统 OBS 的不同 ABI 混在一起。
set(obs_build "${repo}/build_macos_run" CACHE PATH "OBS build directory")
set(contents "${obs_build}/frontend/Debug/XbotGo Studio.app/Contents")
set(frameworks "${contents}/Frameworks")
set(obs_sdk "${obs_build}/libobs/Debug/libobs.framework")
if(NOT EXISTS "${frameworks}/libobs.framework/libobs")
  message(FATAL_ERROR "Build XbotGo Studio Debug first or set obs_build")
endif()
target_compile_definitions(ObsLearningLab PRIVATE OBS_CONTENTS="${contents}")
target_include_directories(
  ObsLearningLab
  PRIVATE
    src src/core src/capture src/ui src/output
    "${repo}/libobs"
    "${obs_build}/config"
    "${obs_sdk}/Headers"
)
target_link_libraries(ObsLearningLab PRIVATE "${obs_sdk}/libobs")
set_target_properties(
  ObsLearningLab
  PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME ObsLearningLab
    MACOSX_BUNDLE_GUI_IDENTIFIER local.xbotgo.study.ObsLearningLab
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER local.xbotgo.study.ObsLearningLab
    BUILD_RPATH "${qt_root}/lib;${frameworks}"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
)
# replay_buffer 在主程序旁查找 OBS 自带的封装助手。开发包引用现成的运行库。
add_custom_command(
  TARGET ObsLearningLab
  POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E create_symlink "${frameworks}" "$<TARGET_FILE_DIR:ObsLearningLab>/../Frameworks"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${contents}/MacOS/obs-ffmpeg-mux" "$<TARGET_FILE_DIR:ObsLearningLab>"
  VERBATIM
)

file(GLOB lessons CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/lessons/*/*.inc")
set_source_files_properties(${lessons} PROPERTIES HEADER_FILE_ONLY TRUE)
target_sources(ObsLearningLab PRIVATE ${lessons} src/core/Activities.inc src/core/Bootstrap.inc src/output/Sink.hpp src/ui/Catalog.hpp)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}/src" FILES ${lessons})
qt_add_resources(ObsLearningLab "examples" PREFIX "/" BASE "src" FILES
  ${lessons} src/core/Engine.cpp src/core/Bootstrap.inc src/output/Sink.hpp src/capture/Devices.cpp)
target_link_libraries(ObsLearningLab PRIVATE "${frameworks}/libswscale.dylib" "${frameworks}/libavutil.dylib")
target_compile_definitions(ObsLearningLab PRIVATE REPO_ROOT="${repo}" LAB_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")

# 采集练习复用 Devices，OBS 只为后续练习链接，当前由 --check-obs 验证运行环境。
qt_add_executable(
  ObsCaptureStarter
  MACOSX_BUNDLE
  src/starter/main.cpp
  src/capture/Devices.cpp
  src/capture/Devices.hpp
)
target_compile_features(ObsCaptureStarter PRIVATE cxx_std_17)
target_compile_definitions(ObsCaptureStarter PRIVATE QT_ROOT="${qt_root}" OBS_CONTENTS="${contents}")
target_include_directories(
  ObsCaptureStarter
  PRIVATE
    src/capture
    "${ff_root}/include"
    "${repo}/libobs"
    "${obs_build}/config"
    "${obs_sdk}/Headers"
)
target_link_libraries(
  ObsCaptureStarter
  PRIVATE Qt6::Widgets Qt6::Multimedia "${obs_sdk}/libobs"
)
set_target_properties(
  ObsCaptureStarter
  PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME ObsCaptureStarter
    MACOSX_BUNDLE_GUI_IDENTIFIER local.xbotgo.study.ObsCaptureStarter
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER local.xbotgo.study.ObsCaptureStarter
    BUILD_RPATH "${qt_root}/lib;${frameworks}"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
)
