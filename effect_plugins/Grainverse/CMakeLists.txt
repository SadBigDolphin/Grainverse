juce_add_plugin(Grainverse
    VERSION 0.1.0
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.grainverse
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE GrVs
    PRODUCT_NAME Grainverse
    FORMATS VST3
    VST3_CATEGORIES Fx Delay
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(GrainverseData NAMESPACE GrainverseData HEADER_NAME GrainverseData.h
    SOURCES parameters.json)
target_sources(Grainverse PRIVATE Source/Processor.cpp Source/Editor.cpp)
target_compile_features(Grainverse PUBLIC cxx_std_20)
target_compile_definitions(Grainverse PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Grainverse PRIVATE GrainverseData juce::juce_audio_processors
    PUBLIC juce::juce_recommended_config_flags)

option(GRAINVERSE_TESTS "Build Grainverse offline and VST3 checks" OFF)
if(GRAINVERSE_TESTS)
    add_executable(GrainverseChecks Tests/Checks.cpp)
    target_link_libraries(GrainverseChecks PRIVATE Grainverse)
    target_include_directories(GrainverseChecks PRIVATE $<TARGET_PROPERTY:Grainverse,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GrainverseChecks PRIVATE $<TARGET_PROPERTY:Grainverse,COMPILE_DEFINITIONS>)

    juce_add_console_app(GrainverseHost VERSION 0.1.0 PRODUCT_NAME GrainverseHost)
    target_sources(GrainverseHost PRIVATE Tests/Host.cpp)
    target_compile_definitions(GrainverseHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(GrainverseHost PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
if(MSVC)
    foreach(t Grainverse GrainverseChecks GrainverseHost)
        if(TARGET ${t})
            target_compile_options(${t} PRIVATE /MP4 /utf-8)
        endif()
    endforeach()
endif()
