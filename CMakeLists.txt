cmake_minimum_required(VERSION 3.15)
project(BarSpectrumAnalyzer VERSION 1.7.0)

# --------------------------------------------------------------------------
# JUCE viene como submodulo de git en ./JUCE
#   git clone --recurse-submodules ...   (o: git submodule update --init)
# --------------------------------------------------------------------------
add_subdirectory(JUCE)

# En la PC de desarrollo se intenta copiar el plugin a la carpeta VST3 al
# compilar. En GitHub Actions (instalador) se apaga: -DLYMAN_COPY_AFTER_BUILD=OFF
option(LYMAN_COPY_AFTER_BUILD "Copy the VST3 to the system plug-in folder after building" ON)

# Identidad definitiva del plugin. NO cambiar PLUGIN_MANUFACTURER_CODE ni
# PLUGIN_CODE despues de distribuirlo: los DAWs guardan esos codigos en los
# proyectos y, si cambian, el plugin ya no se encuentra.
#   Blkt = Blacklight Spectrum Tools (el mismo en todos los plugins de la marca)
#   Lymn = Lyman Bar Analyzer
# Codigos anteriores (siguen instalables en paralelo): v1.0 = Tudo/Bspa,
# version de desarrollo "Bar Spectrum Analyzer Dev" = Tudo/Bsdv.
juce_add_plugin(BarSpectrumAnalyzer
    COMPANY_NAME "Blacklight Spectrum Tools"
    BUNDLE_ID com.blacklightspectrumtools.lymanbaranalyzer
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${LYMAN_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Blkt
    PLUGIN_CODE Lymn
    FORMATS VST3 Standalone
    # Icono del standalone (.exe, barra de tareas, menu Inicio). El VST3 no lleva icono.
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/lyman-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon/lyman-icon.png"
    PRODUCT_NAME "Lyman Bar Analyzer")

juce_generate_juce_header(BarSpectrumAnalyzer)

target_sources(BarSpectrumAnalyzer
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/UI/SpectrumView.cpp
        Source/UI/PhaseView.cpp
        Source/UI/MasterView.cpp
        Source/UI/Skin.cpp)

# Skin de la serie Blacklight (1.7): piezas del render y letras (OFL)
juce_add_binary_data(LymanSkin SOURCES
    assets/skin/chassis.jpg
    assets/skin/chassis_clean.jpg
    assets/skin/btn_lit.png
    assets/skin/btn_unlit.png
    assets/skin/tab_lit.png
    assets/skin/tab_unlit.png
    assets/skin/display_blank.png
    assets/skin/slider_thumb.png
    assets/skin/bezel_tl.png
    assets/skin/bezel_top.png
    assets/skin/bezel_left.png
    assets/skin/logo.png
    assets/skin/logo_clean.png
    assets/skin/SpaceGrotesk-700.ttf
    assets/skin/SpaceMono-Regular.ttf
    assets/skin/SpaceMono-Bold.ttf)

target_compile_definitions(BarSpectrumAnalyzer
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

if(MSVC)
    target_compile_options(BarSpectrumAnalyzer PRIVATE /utf-8)
endif()

target_link_libraries(BarSpectrumAnalyzer
    PRIVATE
        LymanSkin
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
