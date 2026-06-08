#pragma once
#include <pebble.h>

/**
 *  Pitch ratio controlling playback speed and pitch
 *   pitch_numerator / pitch_denominator > 1  = faster, higher pitched
 *   pitch_numerator / pitch_denominator = 1  = neutral speed and pitch
 *   pitch_numerator / pitch_denominator < 1  = slower, deeper pitched
 */
typedef struct
{
    int pitch_numerator;
    int pitch_denominator;
} AnimaleseVoice;

// TODO: I do not know if these personality types map cleanly to any sort of tones. I should address this somehow or
// make up my own personalities.
// TODO: Same as elsewhere, I should probably just pre-compute these values instead of causing math to have to be
// performed at runtime, but I already tested it and want to push so I won't do that now.
/**
 * Predefined voices based on Animal Crossing personality types
 * Use animalese_voice_shift() to fine-tune any of these for a unique character voice
 */
#define AnimaleseVoicePeppy ((AnimaleseVoice){2, 1})    // 2x
#define AnimaleseVoiceJock ((AnimaleseVoice){3, 2})     // 1.5×
#define AnimaleseVoiceSnooty ((AnimaleseVoice){5, 4})   // 1.25×
#define AnimaleseVoiceSmug ((AnimaleseVoice){1, 1})     // 1×
#define AnimaleseVoiceNormal ((AnimaleseVoice){6, 7})   // 0.85×
#define AnimaleseVoiceSisterly ((AnimaleseVoice){3, 4}) // 0.75×
#define AnimaleseVoiceLazy ((AnimaleseVoice){3, 5})     // 0.6×
#define AnimaleseVoiceCranky ((AnimaleseVoice){1, 2})   // 0.5×

typedef void (*AnimaleseFinishCallback)(SpeakerFinishReason reason);

/**
 * Shift a voice up or down by the given number of semitones
 * Positive = faster, higher pitched
 * Negative = slower, lower pitched
 * Clamps to +/-12 semitones
 * @param voice The original voice to shift
 * @param semitones The number of semitones to shift (positive or negative)
 * @returns A new AnimaleseVoice; does not modify the original
 */
AnimaleseVoice animalese_voice_shift(AnimaleseVoice voice, int semitones);

/**
 * Set the playback volume for future animalese_play() calls
 * Volume is a percentage from 0-100; default is 80
 * @param volume The desired volume level (0-100)
 */
void animalese_set_volume(uint8_t volume);

/**
 * Play `text` as Animalese with the given voice
 * @param text The text to speak; only letters A-Z and a-z are supported, all others are treated as spaces
 * @param voice The voice to use for playback
 * @param shorten Whether or not to produce short-tone playback
 * @param callback The function to call when playback finishes
 */
void animalese_play(const char *text, AnimaleseVoice voice, bool shorten, AnimaleseFinishCallback callback);

/**
 * Stop any ongoing Animalese playback immediately
 */
void animalese_stop(void);
