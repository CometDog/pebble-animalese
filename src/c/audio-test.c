#include "animalese.h"
#include <pebble.h>

// MARK: Voice table
typedef struct
{
    const char *name;
    AnimaleseVoice voice;
} VoiceOption;

// TODO: This implies that I should expose this in a more ergonomic way from the "animalese.h" side so a consumer
// doesn't have to duplicate everything like this if they want to add a "selection"
static const VoiceOption s_voices[] = {
    {"Peppy", AnimaleseVoicePeppy}, {"Jock", AnimaleseVoiceJock},     {"Snooty", AnimaleseVoiceSnooty},
    {"Smug", AnimaleseVoiceSmug},   {"Normal", AnimaleseVoiceNormal}, {"Sisterly", AnimaleseVoiceSisterly},
    {"Lazy", AnimaleseVoiceLazy},   {"Cranky", AnimaleseVoiceCranky},
};

// TODO: I could certainly hardcode this now, I did math for testing but I'm not going to change that right before
// pushing and after testing
static const int VOICES_COUNT = sizeof(s_voices) / sizeof(s_voices[0]);

// MARK: UI elements
static Window *s_window;
static TextLayer *s_name_layer;
static TextLayer *s_semitone_layer;
static TextLayer *s_shorten_layer;
static TextLayer *s_status_layer;

// MARK: Voice state
static int s_selected_voice_index = 0;
static int s_semitone_adjustment = 0;
static bool s_shorten_words = false;
static char s_semitone_text_buffer[16];
static char s_shorten_words_text_buffer[16];

static DictationSession *s_dictation_session;

// MARK: UI update

static void prv_set_status(const char *text)
{
    text_layer_set_text(s_status_layer, text);
}

static void prv_update_ui(void)
{
    text_layer_set_text(s_name_layer, s_voices[s_selected_voice_index].name);
    snprintf(s_semitone_text_buffer, sizeof(s_semitone_text_buffer), "%+d semitones", s_semitone_adjustment);
    text_layer_set_text(s_semitone_layer, s_semitone_text_buffer);
    snprintf(s_shorten_words_text_buffer, sizeof(s_shorten_words_text_buffer), "%s",
             s_shorten_words ? "Short words" : "Full words");
    text_layer_set_text(s_shorten_layer, s_shorten_words_text_buffer);
    prv_set_status("Ready");
}

// MARK: Dictation callback

static void prv_on_finish(SpeakerFinishReason reason)
{
    if (reason == SpeakerFinishReasonDone)
    {
        prv_set_status("Ready");
    }
    else
    {
        prv_set_status("Stopped");
    }
}

static void prv_dictation_callback(DictationSession *session, DictationSessionStatus status, char *transcription,
                                   void *context)
{
    if (status == DictationSessionStatusSuccess)
    {
        prv_set_status("Playing");
        const AnimaleseVoice shifted =
            animalese_voice_shift(s_voices[s_selected_voice_index].voice, s_semitone_adjustment);
        animalese_set_volume(100);
        animalese_play(transcription, shifted, s_shorten_words, prv_on_finish);
    }
    else
    {
        prv_set_status("Dictation failed");
    }
}

// MARK: Button handlers

static void prv_select_click(ClickRecognizerRef recognizer, void *context)
{
    dictation_session_start(s_dictation_session);
}

static void prv_select_long(ClickRecognizerRef recognizer, void *context)
{
    animalese_stop();
    s_shorten_words = !s_shorten_words;
    prv_update_ui();
}

static void prv_up_click(ClickRecognizerRef recognizer, void *context)
{
    animalese_stop();
    if (s_semitone_adjustment < 12)
        s_semitone_adjustment++;
    prv_update_ui();
}

static void prv_down_click(ClickRecognizerRef recognizer, void *context)
{
    animalese_stop();
    if (s_semitone_adjustment > -12)
        s_semitone_adjustment--;
    prv_update_ui();
}

static void prv_up_long_click(ClickRecognizerRef recognizer, void *context)
{
    animalese_stop();
    s_selected_voice_index = (s_selected_voice_index + 1) % VOICES_COUNT;
    prv_update_ui();
}

static void prv_down_long_click(ClickRecognizerRef r, void *ctx)
{
    animalese_stop();
    s_selected_voice_index = (s_selected_voice_index - 1 + VOICES_COUNT) % VOICES_COUNT;
    prv_update_ui();
}

static void prv_config_provider(void *ctx)
{
    window_single_click_subscribe(BUTTON_ID_SELECT, prv_select_click);
    window_long_click_subscribe(BUTTON_ID_SELECT, 500, prv_select_long, NULL);
    window_single_click_subscribe(BUTTON_ID_UP, prv_up_click);
    window_long_click_subscribe(BUTTON_ID_UP, 500, prv_up_long_click, NULL);
    window_single_click_subscribe(BUTTON_ID_DOWN, prv_down_click);
    window_long_click_subscribe(BUTTON_ID_DOWN, 500, prv_down_long_click, NULL);
}

// MARK: Window lifecycle

static void prv_window_load(Window *window)
{
    Layer *root = window_get_root_layer(window);
    GRect bounds = layer_get_bounds(root);

    s_name_layer = text_layer_create(GRect(8, 10, bounds.size.w - 16, 40));
    text_layer_set_font(s_name_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28_BOLD));
    text_layer_set_text_alignment(s_name_layer, GTextAlignmentCenter);
    layer_add_child(root, text_layer_get_layer(s_name_layer));

    s_semitone_layer = text_layer_create(GRect(8, 50, bounds.size.w - 16, 40));
    text_layer_set_font(s_semitone_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28));
    text_layer_set_text_alignment(s_semitone_layer, GTextAlignmentCenter);
    layer_add_child(root, text_layer_get_layer(s_semitone_layer));

    s_shorten_layer = text_layer_create(GRect(8, 90, bounds.size.w - 16, 40));
    text_layer_set_font(s_shorten_layer, fonts_get_system_font(FONT_KEY_GOTHIC_28));
    text_layer_set_text_alignment(s_shorten_layer, GTextAlignmentCenter);
    layer_add_child(root, text_layer_get_layer(s_shorten_layer));

    s_status_layer = text_layer_create(GRect(8, bounds.size.h - 28, bounds.size.w - 16, 28));
    text_layer_set_font(s_status_layer, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
    text_layer_set_text_alignment(s_status_layer, GTextAlignmentCenter);
    layer_add_child(root, text_layer_get_layer(s_status_layer));

    prv_update_ui();
}

static void prv_window_unload(Window *window)
{
    animalese_stop();
    text_layer_destroy(s_name_layer);
    text_layer_destroy(s_semitone_layer);
    text_layer_destroy(s_shorten_layer);
    text_layer_destroy(s_status_layer);
}

// MARK: App lifecycle callbacks

static void prv_init(void)
{
    s_dictation_session = dictation_session_create(256, prv_dictation_callback, NULL);

    s_window = window_create();
    window_set_background_color(s_window, GColorWhite);
    window_set_window_handlers(s_window, (WindowHandlers){
                                             .load = prv_window_load,
                                             .unload = prv_window_unload,
                                         });
    window_set_click_config_provider(s_window, prv_config_provider);
    window_stack_push(s_window, true);
}

static void prv_deinit(void)
{
    animalese_stop();
    dictation_session_destroy(s_dictation_session);
    window_destroy(s_window);
}

int main(void)
{
    prv_init();
    app_event_loop();
    prv_deinit();
}