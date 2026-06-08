#include "animalese.h"

// MARK: Resource layout
// Matches animalese.raw, do not touch unless you know what you're doing (I don't)
#define ANIMALESE_RATE 8000
#define ANIMALESE_LETTER_DURATION_MS 150
#define SAMPLES_PER_LETTER ((ANIMALESE_RATE * ANIMALESE_LETTER_DURATION_MS) / 1000)
#define OUT_BUFFER_SIZE (SAMPLES_PER_LETTER * 2) // handles down to 0.5× speed

// MARK: Private state

static int8_t s_letter_buffer[SAMPLES_PER_LETTER];
static int8_t s_output_buffer[OUT_BUFFER_SIZE];
static AnimaleseFinishCallback s_on_finish = NULL;
static uint8_t s_volume = 80; // 0-100

// MARK: Internal helpers

// Uppercase a single ASCII letter, leaves non-letters unchanged
static char prv_to_upper(char letter)
{
    if (letter >= 'a' && letter <= 'z')
    {
        letter -= 32;
    }
    return letter;
}

// Emit the shortened form of a word into the output buffer
// Words > 1 letter get first+last; single-letter words get just that letter
// `insert_start_position` is incremented internally as needed
static void prv_shorten_word(char *buffer, int *insert_start_position, char first_letter, int word_length,
                             char last_letter)
{
    buffer[(*insert_start_position)++] = first_letter;
    if (word_length > 1)
    {
        buffer[(*insert_start_position)++] = last_letter;
    }
}

static void prv_on_speaker_finish(SpeakerFinishReason reason, void *context)
{
    if (s_on_finish)
    {
        s_on_finish(reason);
    }
}

// TODO: Running this totally locks up the UI. I haven't bothered to see why.
// Write all `total` bytes to the speaker stream in 256-byte chunks.
// If the speaker buffer is full (returns 0), sleep 10 ms (~80 samples) and retry.
static void prv_write_all(const int8_t *buffer, int total)
{
    int bytes_written = 0;
    while (bytes_written < total)
    {
        int chunk = total - bytes_written;
        // TODO: The caller should be sure that the chunks are in 256 bytes, but I should also handle this more
        // elegantly
        if (chunk > 256)
        {
            chunk = 256;
        }
        int bytes_accepted = (int)speaker_stream_write(buffer + bytes_written, (uint32_t)chunk);
        if (bytes_accepted > 0)
        {
            bytes_written += bytes_accepted;
        }
        else
        {
            psleep(10);
        }
    }
}

// MARK: Voice shift

// TODO: This was meanintfully useful for testing but it is a bit silly to be embedding values to perform math rather
// than just hardcoding absolute values of the results of that math
// Approximations for semitone multipliers (index =
// semitone) Close enough for nearest-neighbour resampling
static const int8_t s_semitone_numerator[13] = {1, 16, 9, 6, 5, 4, 7, 3, 8, 5, 16, 15, 2};
static const int8_t s_semitone_denominator[13] = {1, 15, 8, 5, 4, 3, 5, 2, 5, 3, 9, 8, 1};

// Greatest common divisor
static int prv_gcd(int a, int b)
{
    while (b)
    {
        int remainder = a % b;
        a = b;
        b = remainder;
    }
    return a;
}

// MARK: Public API

AnimaleseVoice animalese_voice_shift(AnimaleseVoice voice, int semitones)
{
    if (semitones == 0)
    {
        return voice;
    }
    int absolute_semitones = semitones < 0 ? -semitones : semitones;
    if (absolute_semitones > 12)
    {
        absolute_semitones = 12;
    }
    int semitone_numerator = s_semitone_numerator[absolute_semitones];
    int semitone_denominator = s_semitone_denominator[absolute_semitones];
    int new_numerator =
        (semitones > 0) ? voice.pitch_numerator * semitone_numerator : voice.pitch_numerator * semitone_denominator;
    int new_denominator =
        (semitones > 0) ? voice.pitch_denominator * semitone_denominator : voice.pitch_denominator * semitone_numerator;
    int common_factor = prv_gcd(new_numerator, new_denominator);
    return (AnimaleseVoice){new_numerator / common_factor, new_denominator / common_factor};
}

void animalese_set_volume(uint8_t volume)
{
    if (volume > 100)
    {
        volume = 100;
    }
    s_volume = volume;
}

void animalese_play(const char *text, AnimaleseVoice voice, bool shorten, AnimaleseFinishCallback callback)
{
    s_on_finish = callback;

    int pitch_numerator = voice.pitch_numerator;
    int pitch_denominator = voice.pitch_denominator;

    if (!speaker_stream_open(SpeakerPcmFormat_8kHz_8bit, s_volume))
    {
        APP_LOG(APP_LOG_LEVEL_ERROR, "animalese: stream_open failed (spk=%d)", (int)speaker_get_status());
        return;
    }

    speaker_set_finish_callback(prv_on_speaker_finish, NULL);

    int out_samples_per_letter = (SAMPLES_PER_LETTER * pitch_denominator) / pitch_numerator;
    int silence_samples = out_samples_per_letter / 2;

    // Build the text to process
    // In short mode, strip non-letters and take first and last letter of each word
    const char *text_to_process;
    char processed_buffer[256];

    // TODO: The only supported letters are A-Z, since that is all the wav file had. I clamp around this for now but
    // it'd be nice if there was a more complete handling for things like accented latin characters or other symbols
    // (hyphens). It'd also be _nice_ to support Japanese
    if (shorten)
    {
        int insert_position = 0;
        int input_word = 0;
        int word_length = 0;
        char first_letter = 0;
        char last_letter = 0;

        for (int i = 0; text[i] != '\0' && insert_position < 255; i++)
        {
            char letter = prv_to_upper(text[i]);

            if (letter >= 'A' && letter <= 'Z')
            {
                if (!input_word)
                {
                    input_word = 1;
                    word_length = 0;
                    first_letter = letter;
                }
                word_length++;
                last_letter = letter;
            }
            else if (input_word)
            {
                prv_shorten_word(processed_buffer, &insert_position, first_letter, word_length, last_letter);
                input_word = 0;
            }
        }
        if (input_word)
            prv_shorten_word(processed_buffer, &insert_position, first_letter, word_length, last_letter);
        processed_buffer[insert_position] = '\0';
        text_to_process = processed_buffer;
    }
    else
    {
        text_to_process = text;
    }

    for (int letter_index = 0; text_to_process[letter_index] != '\0'; letter_index++)
    {
        char letter = prv_to_upper(text_to_process[letter_index]);

        // TODO: I am doubling up on these checks (above I do the same to process letter-by-letter for shorten) so this
        // is a very minor DRY smell
        if (letter >= 'A' && letter <= 'Z')
        {
            uint32_t byte_offset = (uint32_t)(letter - 'A') * SAMPLES_PER_LETTER;
            resource_load_byte_range(resource_get_handle(RESOURCE_ID_ANIMALESE_RAW), byte_offset,
                                     (uint8_t *)s_letter_buffer, SAMPLES_PER_LETTER);

            // Nearest-neighbour pitch-shift
            // output[i] = source[i * numerator / denominator]
            for (int output_sample = 0; output_sample < out_samples_per_letter; output_sample++)
            {
                int source_sample = (output_sample * pitch_numerator) / pitch_denominator;
                if (source_sample >= SAMPLES_PER_LETTER)
                    source_sample = SAMPLES_PER_LETTER - 1;
                s_output_buffer[output_sample] = s_letter_buffer[source_sample];
            }

            prv_write_all(s_output_buffer, out_samples_per_letter);
        }
        else
        {
            // Space / punctuation is half-letter silence
            memset(s_output_buffer, 0, silence_samples);
            prv_write_all(s_output_buffer, silence_samples);
        }
    }

    speaker_stream_close();
}

void animalese_stop(void)
{
    speaker_stop();
}