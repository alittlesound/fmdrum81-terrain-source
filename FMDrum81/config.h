#define PLUG_NAME "FMDrum81"
#define PLUG_MFR "alittlesound"
#define PLUG_VERSION_HEX 0x00010401
#define PLUG_VERSION_STR "1.4.1"
#define PLUG_UNIQUE_ID 'Fm81'
#define PLUG_MFR_ID 'Alts'
#define PLUG_URL_STR "https://alittlesoundstudios.com/plugins/fmdrum81/"
#define PLUG_EMAIL_STR "info@alittlesoundstudios.com"
#define PLUG_COPYRIGHT_STR "Copyright 2026 alittlesound. GPL-3.0. Based on the open-source LXR-02 firmware by Erica Synths."
#define PLUG_CLASS_NAME FMDrum81

#define BUNDLE_NAME "FMDrum81"
#define BUNDLE_MFR "alittlesound"
#define BUNDLE_DOMAIN "com"

// stereo, or main + a stereo output for each of the six voices (a voice set to Out "Dir" plays there)
#define PLUG_CHANNEL_IO " \
0-2 \
0-2.2.2.2.2.2.2"

#define PLUG_LATENCY 0
#define PLUG_TYPE 1
#define PLUG_DOES_MIDI_IN 1
#define PLUG_DOES_MIDI_OUT 1
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 1
#define PLUG_HAS_UI 1
#define PLUG_WIDTH 1600
#define PLUG_HEIGHT 1000
#define PLUG_FPS 30
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 0

#define SHARED_RESOURCES_SUBPATH "FMDrum81"

#define AUV2_ENTRY FMDrum81_Entry
#define AUV2_ENTRY_STR "FMDrum81_Entry"
#define AUV2_FACTORY FMDrum81_Factory
#define AUV2_VIEW_CLASS FMDrum81_View
#define AUV2_VIEW_CLASS_STR "FMDrum81_View"

#define AAX_TYPE_IDS 'FM81'
#define AAX_PLUG_MFR_STR "alittlesound"
#define AAX_PLUG_NAME_STR "FMDrum81\nFM81"
#define AAX_DOES_AUDIOSUITE 0
#define AAX_PLUG_CATEGORY_STR "Synth"
#define AAX_AOS_STRS "Out 3/4"
#define VST3_SUBCATEGORY "Instrument|Drum"
#define CLAP_MANUAL_URL "https://alittlesoundstudios.com/plugins/fmdrum81/manual/"
#define CLAP_SUPPORT_URL "https://alittlesoundstudios.com/support/"
#define CLAP_DESCRIPTION "FM/virtual-analog drum machine based on the open-source LXR-02 firmware"
#define CLAP_FEATURES "instrument", "drum-machine"

#define APP_NUM_CHANNELS 2
#define APP_N_VECTOR_WAIT 0
#define APP_MULT 1
#define APP_COPY_AUV3 0
#define APP_SIGNAL_VECTOR_SIZE 64

#define ROBOTO_FN "Roboto-Regular.ttf"

// Polar licence keys (tools/licence/als_polar.h): FMDrum81's License Keys benefit, in the store and in the sandbox.
#define ALS_POLAR_BENEFIT_LIVE "52cd128b-b49e-4c99-8dab-48b340287667"
#define ALS_POLAR_BENEFIT_SANDBOX ""
// The released build seals its licence file with a private secret that is not published. Builds from this
// source use this placeholder (pass -DALS_LICENCE_SECRET=\"...\" to use your own); they work the same, but a
// computer activated with a released build has to be activated again with this one.
#ifndef ALS_LICENCE_SECRET
#define ALS_LICENCE_SECRET "public-source-build"
#endif

// Side-by-side test build (cmake -DALS_TEST_BUILD=ON, tools/cmake/als_variant.cmake): its own IDs and names, so
// a DAW shows "FMDrum81 (test)" next to the released FMDrum81 and never mixes up their sessions. Installed as FMDrum81-test.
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
  #define PLUG_NAME "FMDrum81 (test)"
  #define PLUG_UNIQUE_ID 'Fm8T'
  #define BUNDLE_NAME "FMDrum81Test"
  #define AUV2_ENTRY FMDrum81Test_Entry
  #define AUV2_ENTRY_STR "FMDrum81Test_Entry"
  #define AUV2_FACTORY FMDrum81Test_Factory
  #define AUV2_VIEW_CLASS FMDrum81Test_View
  #define AUV2_VIEW_CLASS_STR "FMDrum81Test_View"
  #define AAX_TYPE_IDS 'Fm8T'
#endif
