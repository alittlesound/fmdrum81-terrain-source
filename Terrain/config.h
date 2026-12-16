#define PLUG_NAME "Terrain"
#define PLUG_MFR "alittlesound"
#define PLUG_VERSION_HEX 0x00010101
#define PLUG_VERSION_STR "1.1.1"
#define PLUG_UNIQUE_ID 'TrRn'
#define PLUG_MFR_ID 'Alts'
#define PLUG_URL_STR "https://alittlesoundstudios.com/plugins/terrain/"
#define PLUG_EMAIL_STR "info@alittlesoundstudios.com"
#define PLUG_COPYRIGHT_STR "Copyright 2026 alittlesound. GPL-3.0. Pattern engine by Emilie Gillet (GPL-3.0)."
#define PLUG_CLASS_NAME Terrain

#define BUNDLE_NAME "Terrain"
#define BUNDLE_MFR "alittlesound"
#define BUNDLE_DOMAIN "com"

// A MIDI effect (AU type aumi: Logic's MIDI FX slot) that declares a silent stereo output, as Meloddity, Oddstep
// and OddArp do: Live won't open a VST3 without an audio output, and Logic on Apple silicon (which runs MIDI FX out
// of process) has trouble with MIDI FX that have no audio bus. The output is always silent.
#define PLUG_CHANNEL_IO "0-2"

#define PLUG_LATENCY 0
#define PLUG_TYPE 2
#define PLUG_DOES_MIDI_IN 1
#define PLUG_DOES_MIDI_OUT 1
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 1
#define PLUG_HAS_UI 1
// The layout's size; the window is this times the scale (Terrain.h). At "100%" (0.75): 1200 x 612, drawer open 1200 x 840.
#define PLUG_WIDTH 1600
#define PLUG_HEIGHT 816
#define PLUG_FPS 30
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 0

#define SHARED_RESOURCES_SUBPATH "Terrain"

#define AUV2_ENTRY Terrain_Entry
#define AUV2_ENTRY_STR "Terrain_Entry"
#define AUV2_FACTORY Terrain_Factory
#define AUV2_VIEW_CLASS Terrain_View
#define AUV2_VIEW_CLASS_STR "Terrain_View"

#define AAX_TYPE_IDS 'TrRn'
#define AAX_PLUG_MFR_STR "alittlesound"
#define AAX_PLUG_NAME_STR "Terrain\nTrRn"
#define AAX_DOES_AUDIOSUITE 0
#define AAX_PLUG_CATEGORY_STR "Effect"
#define VST3_SUBCATEGORY "Instrument|Generator"
#define CLAP_MANUAL_URL "https://alittlesoundstudios.com/plugins/terrain/manual/"
#define CLAP_SUPPORT_URL "https://alittlesoundstudios.com/support/"
#define CLAP_DESCRIPTION "Topographic drum pattern generator: a map of drum patterns, Euclidean loops, eight LFOs, MIDI notes out"
#define CLAP_FEATURES "note-effect", "drum-machine"

#define APP_NUM_CHANNELS 2
#define APP_N_VECTOR_WAIT 0
#define APP_MULT 1
#define APP_COPY_AUV3 0
#define APP_SIGNAL_VECTOR_SIZE 64

#define FONT_REGULAR_FN "TitilliumWeb-Regular.ttf"
#define FONT_SEMIBOLD_FN "TitilliumWeb-SemiBold.ttf"
#define FONT_BOLD_FN "TitilliumWeb-Bold.ttf"

// Polar licence keys (tools/licence/als_polar.h): Terrain's License Keys benefit, in the store and in the sandbox.
#define ALS_POLAR_BENEFIT_LIVE "2808f66b-0ef9-476c-9058-98e16860369a"
#define ALS_POLAR_BENEFIT_SANDBOX ""
// The released build seals its licence file with a private secret that is not published. Builds from this
// source use this placeholder (pass -DALS_LICENCE_SECRET=\"...\" to use your own); they work the same, but a
// computer activated with a released build has to be activated again with this one.
#ifndef ALS_LICENCE_SECRET
#define ALS_LICENCE_SECRET "public-source-build"
#endif

// Side-by-side test build (cmake -DALS_TEST_BUILD=ON, tools/cmake/als_variant.cmake): its own IDs and names, so
// a DAW shows "Terrain (test)" next to the released Terrain and never mixes up their sessions. Installed as Terrain-test.
#ifdef ALS_TEST_BUILD
  #undef PLUG_NAME
  #undef PLUG_UNIQUE_ID
  #undef BUNDLE_NAME
  #undef AUV2_ENTRY
  #undef AUV2_ENTRY_STR
  #undef AUV2_FACTORY
  #undef AUV2_VIEW_CLASS
  #undef AUV2_VIEW_CLASS_STR
  #undef AAX_TYPE_IDS
  #define PLUG_NAME "Terrain (test)"
  #define PLUG_UNIQUE_ID 'TrRT'
  #define BUNDLE_NAME "TerrainTest"
  #define AUV2_ENTRY TerrainTest_Entry
  #define AUV2_ENTRY_STR "TerrainTest_Entry"
  #define AUV2_FACTORY TerrainTest_Factory
  #define AUV2_VIEW_CLASS TerrainTest_View
  #define AUV2_VIEW_CLASS_STR "TerrainTest_View"
  #define AAX_TYPE_IDS 'TrRT'
#endif
