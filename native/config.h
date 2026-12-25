#define PLUG_NAME "SDNReverb"
#define PLUG_MFR "SDN"
#define PLUG_VERSION_HEX 0x00010100
#define PLUG_VERSION_STR "1.1.0"
#define PLUG_UNIQUE_ID 'SdnR'
#define PLUG_MFR_ID 'SdnA'
#define PLUG_URL_STR ""
#define PLUG_EMAIL_STR ""
#define PLUG_COPYRIGHT_STR "SDN Reverb"
#define PLUG_CLASS_NAME SDNReverb

#define BUNDLE_NAME "SDNReverb"
#define BUNDLE_MFR "SDN"
#define BUNDLE_DOMAIN "com"

#define SHARED_RESOURCES_SUBPATH "SDNReverb"

#ifdef APP_API
#define PLUG_CHANNEL_IO "2-8"
#elif defined(VST3_API)
#define PLUG_CHANNEL_IO "2-2 2-6 2-8"
#else
#define PLUG_CHANNEL_IO "2-2 1-2 2-6 1-6 2-8 1-8"
#endif

#define PLUG_LATENCY 0
#define PLUG_TYPE 0
#define PLUG_DOES_MIDI_IN 0
#define PLUG_DOES_MIDI_OUT 0
#define PLUG_DOES_MPE 0
#define PLUG_DOES_STATE_CHUNKS 0
#define PLUG_HAS_UI 1
#define PLUG_WIDTH 960
#define PLUG_HEIGHT 640
#define PLUG_FPS 60
#define PLUG_SHARED_RESOURCES 0
#define PLUG_HOST_RESIZE 0

#define AUV2_ENTRY SDNReverb_Entry
#define AUV2_ENTRY_STR "SDNReverb_Entry"
#define AUV2_FACTORY SDNReverb_Factory
#define AUV2_VIEW_CLASS SDNReverb_View
#define AUV2_VIEW_CLASS_STR "SDNReverb_View"

#define AAX_TYPE_IDS 'IEF1', 'IEF2'
#define AAX_TYPE_IDS_AUDIOSUITE 'IEA1', 'IEA2'
#define AAX_PLUG_MFR_STR "SdnA"
#define AAX_PLUG_NAME_STR "SDNReverb\nSdnR"
#define AAX_PLUG_CATEGORY_STR "Effect"
#define AAX_DOES_AUDIOSUITE 1

#define VST3_SUBCATEGORY "Fx|Reverb"

#define CLAP_MANUAL_URL ""
#define CLAP_SUPPORT_URL ""
#define CLAP_DESCRIPTION "Spatial scattering delay network reverb"
#define CLAP_FEATURES "audio-effect", "reverb", "stereo"

#define APP_NUM_CHANNELS 8
#define APP_N_VECTOR_WAIT 0
#define APP_MULT 1
#define APP_COPY_AUV3 0
#define APP_SIGNAL_VECTOR_SIZE 64

#define ROBOTO_FN "Roboto-Regular.ttf"
