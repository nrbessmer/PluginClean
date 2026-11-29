cmake_minimum_required(VERSION 3.22)
project(PluginClean VERSION 2.0.0)
set(CMAKE_CXX_STANDARD 17)
if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "" FORCE)
  enable_language(OBJCXX)
endif()
if(NOT DEFINED JUCE_PATH)
  set(JUCE_PATH "${CMAKE_SOURCE_DIR}/../../JUCE" CACHE PATH "Path to JUCE")
endif()
add_subdirectory("${JUCE_PATH}" juce_build)

juce_add_binary_data(PluginCleanData SOURCES Resources/TullyLogo.png)
juce_add_gui_app(PluginClean
    PRODUCT_NAME "PluginClean"
    COMPANY_NAME "Tully EDM Vibe"
    BUNDLE_ID com.TullyEDMVibe.PluginClean
    ICON_BIG Resources/TullyIcon.png
    VERSION ${PROJECT_VERSION})
target_sources(PluginClean PRIVATE Source/Main.cpp)
if(APPLE)
  target_sources(PluginClean PRIVATE Source/PlatformMac.mm)
  target_link_libraries(PluginClean PRIVATE "-framework Foundation")
else()
  target_sources(PluginClean PRIVATE Source/PlatformWin.cpp)
  target_link_libraries(PluginClean PRIVATE version shell32 advapi32)
endif()
target_include_directories(PluginClean PRIVATE Source)
target_compile_definitions(PluginClean PRIVATE TULLY_FORCE_UNLICENSED=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 PLUGINCLEAN_VERSION="${PROJECT_VERSION}"
                           JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:PluginClean,JUCE_PRODUCT_NAME>"
                           JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:PluginClean,JUCE_VERSION>")
target_link_libraries(PluginClean PRIVATE PluginCleanData juce::juce_gui_extra juce::juce_audio_processors PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
