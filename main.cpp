#include <Nova/Nova.hpp>
#include <Rune/Rune.hpp>
#include <Rune/Texture.hpp>
#include <Rune/SpriteBatch.hpp>
#include <DOOM/DOOM.h>
#include "miniaudio.h"
#define TSF_IMPLEMENTATION
#include "tsf.h"

#define WIDTH 320
#define HEIGHT 200
#define SCALE 4

// Globals for TSF and audio buffering
static tsf* g_tsf = nullptr;

constexpr size_t TSF_BUFFER_FRAMES = 2048;
static int16_t tsf_buffer[TSF_BUFFER_FRAMES * 2]; // stereo interleaved
static size_t tsf_buffer_write_pos = 0;
static size_t tsf_buffer_read_pos = 0;

doom_key_t nova_key_to_doom_key(Key novaKey) {
    switch (novaKey) {
        case Key::KEY_TAB: return DOOM_KEY_TAB;
        case Key::KEY_RETURN: return DOOM_KEY_ENTER;
        case Key::KEY_ESCAPE: return DOOM_KEY_ESCAPE;
        case Key::KEY_SPACE: return DOOM_KEY_SPACE;
        case Key::KEY_APOSTROPHE: return DOOM_KEY_APOSTROPHE;
        case Key::KEY_KP_MULTIPLY: return DOOM_KEY_MULTIPLY;
        case Key::KEY_COMMA: return DOOM_KEY_COMMA;
        case Key::KEY_MINUS: return DOOM_KEY_MINUS;
        case Key::KEY_PERIOD: return DOOM_KEY_PERIOD;
        case Key::KEY_SLASH: return DOOM_KEY_SLASH;
        case Key::KEY__0: return DOOM_KEY_0;
        case Key::KEY__1: return DOOM_KEY_1;
        case Key::KEY__2: return DOOM_KEY_2;
        case Key::KEY__3: return DOOM_KEY_3;
        case Key::KEY__4: return DOOM_KEY_4;
        case Key::KEY__5: return DOOM_KEY_5;
        case Key::KEY__6: return DOOM_KEY_6;
        case Key::KEY__7: return DOOM_KEY_7;
        case Key::KEY__8: return DOOM_KEY_8;
        case Key::KEY__9: return DOOM_KEY_9;
        case Key::KEY_SEMICOLON: return DOOM_KEY_SEMICOLON;
        case Key::KEY_EQUALS: return DOOM_KEY_EQUALS;
        case Key::KEY_LEFTBRACKET: return DOOM_KEY_LEFT_BRACKET;
        case Key::KEY_RIGHTBRACKET: return DOOM_KEY_RIGHT_BRACKET;
        case Key::KEY_A: return DOOM_KEY_A;
        case Key::KEY_B: return DOOM_KEY_B;
        case Key::KEY_C: return DOOM_KEY_C;
        case Key::KEY_D: return DOOM_KEY_D;
        case Key::KEY_E: return DOOM_KEY_E;
        case Key::KEY_F: return DOOM_KEY_F;
        case Key::KEY_G: return DOOM_KEY_G;
        case Key::KEY_H: return DOOM_KEY_H;
        case Key::KEY_I: return DOOM_KEY_I;
        case Key::KEY_J: return DOOM_KEY_J;
        case Key::KEY_K: return DOOM_KEY_K;
        case Key::KEY_L: return DOOM_KEY_L;
        case Key::KEY_M: return DOOM_KEY_M;
        case Key::KEY_N: return DOOM_KEY_N;
        case Key::KEY_O: return DOOM_KEY_O;
        case Key::KEY_P: return DOOM_KEY_P;
        case Key::KEY_Q: return DOOM_KEY_Q;
        case Key::KEY_R: return DOOM_KEY_R;
        case Key::KEY_S: return DOOM_KEY_S;
        case Key::KEY_T: return DOOM_KEY_T;
        case Key::KEY_U: return DOOM_KEY_U;
        case Key::KEY_V: return DOOM_KEY_V;
        case Key::KEY_W: return DOOM_KEY_W;
        case Key::KEY_X: return DOOM_KEY_X;
        case Key::KEY_Y: return DOOM_KEY_Y;
        case Key::KEY_Z: return DOOM_KEY_Z;
        case Key::KEY_BACKSPACE: return DOOM_KEY_BACKSPACE;
        case Key::KEY_LCTRL:
        case Key::KEY_RCTRL: return DOOM_KEY_CTRL;
        case Key::KEY_LEFT: return DOOM_KEY_LEFT_ARROW;
        case Key::KEY_UP: return DOOM_KEY_UP_ARROW;
        case Key::KEY_RIGHT: return DOOM_KEY_RIGHT_ARROW;
        case Key::KEY_DOWN: return DOOM_KEY_DOWN_ARROW;
        case Key::KEY_LSHIFT:
        case Key::KEY_RSHIFT: return DOOM_KEY_SHIFT;
        case Key::KEY_LALT:
        case Key::KEY_RALT: return DOOM_KEY_ALT;
        case Key::KEY_F1: return DOOM_KEY_F1;
        case Key::KEY_F2: return DOOM_KEY_F2;
        case Key::KEY_F3: return DOOM_KEY_F3;
        case Key::KEY_F4: return DOOM_KEY_F4;
        case Key::KEY_F5: return DOOM_KEY_F5;
        case Key::KEY_F6: return DOOM_KEY_F6;
        case Key::KEY_F7: return DOOM_KEY_F7;
        case Key::KEY_F8: return DOOM_KEY_F8;
        case Key::KEY_F9: return DOOM_KEY_F9;
        case Key::KEY_F10: return DOOM_KEY_F10;
        case Key::KEY_F11: return DOOM_KEY_F11;
        case Key::KEY_F12: return DOOM_KEY_F12;
        case Key::KEY_PAUSE: return DOOM_KEY_PAUSE;

        default: return DOOM_KEY_UNKNOWN;
    }
}


void handle_midi_message(tsf* tsf, uint32_t midi_msg) {
    uint8_t status = midi_msg & 0xFF;
    uint8_t data1 = (midi_msg >> 8) & 0xFF;
    uint8_t data2 = (midi_msg >> 16) & 0xFF;

    uint8_t command = status & 0xF0;
    uint8_t channel = status & 0x0F;

    switch (command) {
        case 0x90: // Note On
            if (data2 > 0) {
                tsf_note_on(tsf, channel, data1, data2 / 127.0f);
            } else {
                tsf_note_off(tsf, channel, data1);
            }
            break;
        case 0x80: // Note Off
            tsf_note_off(tsf, channel, data1);
            break;
        default:
            // ignore other messages for now
            break;
    }
}

void miniaudio_callback(ma_device* device, void* output, const void* input, ma_uint32 frameCount)
{
    (void)input;
    int16_t* dst = (int16_t*)output;

    // Process all pending MIDI messages from Doom, forward to TinySoundFont
    uint32_t midi_msg;
    while ((midi_msg = doom_tick_midi()) != 0) {
        handle_midi_message(g_tsf, midi_msg);
    }

    // Refill TSF buffer if low on data
    size_t tsf_buffer_fill_level = (tsf_buffer_write_pos + TSF_BUFFER_FRAMES * 2 - tsf_buffer_read_pos) % (TSF_BUFFER_FRAMES * 2);
    const size_t MIN_TSF_BUFFER_FILL = 1024 * 2; // frames * channels

    if (tsf_buffer_fill_level < MIN_TSF_BUFFER_FILL) {
        // Render 1024 frames stereo interleaved into ring buffer at write pos
        size_t offset = tsf_buffer_write_pos;
        if (g_tsf) {
            tsf_render_short(g_tsf, &tsf_buffer[offset], 1024, 0);
        } else {
            // Fill with silence or skip
            memset(&tsf_buffer[offset], 0, 1024 * 2 * sizeof(int16_t));
        }

        // Advance write pointer (wrap)
        tsf_buffer_write_pos = (tsf_buffer_write_pos + 1024 * 2) % (TSF_BUFFER_FRAMES * 2);
    }

    // Get Doom sound effect buffer: 1024 mono samples (2048 bytes)
    int16_t* doom_sfx = doom_get_sound_buffer();

    // Mix Doom SFX and TSF music into output buffer (stereo)
    for (ma_uint32 i = 0; i < frameCount; ++i) {
        // Doom mono sample duplicated to stereo
        int16_t doom_sample = (i < 1024) ? doom_sfx[i] : 0;

        // TSF stereo samples from ring buffer (handle wrap)
        int16_t tsf_left = tsf_buffer[tsf_buffer_read_pos];
        int16_t tsf_right = tsf_buffer[tsf_buffer_read_pos + 1];

        // Mix Doom SFX and TSF (simple clamp)
        int mixed_left = doom_sample + tsf_left;
        int mixed_right = doom_sample + tsf_right;

        if (mixed_left > 32767) mixed_left = 32767;
        if (mixed_left < -32768) mixed_left = -32768;
        if (mixed_right > 32767) mixed_right = 32767;
        if (mixed_right < -32768) mixed_right = -32768;

        dst[i * 2 + 0] = (int16_t)mixed_left;
        dst[i * 2 + 1] = (int16_t)mixed_right;

        // Advance TSF read pointer (wrap)
        tsf_buffer_read_pos = (tsf_buffer_read_pos + 2) % (TSF_BUFFER_FRAMES * 2);
    }
}



int main(int argc, char** argv) {
    Flux::Info("Creating window...");
    Nova::Window window("Dune (Rune DOOM)", WIDTH * SCALE, HEIGHT * SCALE);
    
    Flux::Info("Getting platform data...");
    Nova::X11PlatformData* platformData = (Nova::X11PlatformData*)window.platformData;
    
    Flux::Info("Initializing Rune...");
    Rune::Initialize(platformData->display, static_cast<uint32_t>(platformData->window), WIDTH * SCALE, HEIGHT * SCALE, false);
    
    Flux::Info("Start main loop");
    int i = 0;

    doom_init(argc, argv, 0);

    doom_update();
    
    const unsigned char* framebuffer = doom_get_framebuffer(4 /* RGBA */);


    ma_device_config deviceConfig = ma_device_config_init(ma_device_type_playback);
    deviceConfig.playback.format   = ma_format_s16;
    deviceConfig.playback.channels = 2;
    deviceConfig.sampleRate        = 44100;
    deviceConfig.dataCallback      = miniaudio_callback;
    deviceConfig.pUserData         = nullptr;

    ma_device device;
    if (ma_device_init(nullptr, &deviceConfig, &device) != MA_SUCCESS) {
        Flux::Error("Failed to initialize audio device.");
        return 1;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        Flux::Error("Failed to start audio device.");
        ma_device_uninit(&device);
        return 1;
    }


    Rune::Texture* texture = new Rune::Texture(WIDTH, HEIGHT, 4 * WIDTH, (unsigned char*)framebuffer, Rune::SamplingMode::Nearest);
    Rune::SpriteBatch* batch = new Rune::SpriteBatch(texture, Rune::SpriteOrigin::TopLeft);

    int lastMouseX = 0;
    int lastMouseY = 0;

    window.LockCursor();

    g_tsf = tsf_load_filename("gm.sf2");
    if (!g_tsf) {
        Flux::Error("Failed to load SoundFont gm.sf2");
        return 1;
    }
    tsf_set_output(g_tsf, TSF_STEREO_INTERLEAVED, 44100, -10.0f);

    while (window.PollEvents()) {
        while (window.HasEvents())
        {
            Nova::Event* event = window.PopEvent();

            if (auto keyDown = dynamic_cast<Nova::KeyDownEvent*>(event)) {
                doom_key_down(nova_key_to_doom_key(keyDown->key));
                if (keyDown->key == Key::KEY_ESCAPE) {
                    window.UnlockCursor();
                }
                else {
                    window.LockCursor();
                }

            }
            if (auto keyUp = dynamic_cast<Nova::KeyUpEvent*>(event)) {
                doom_key_up(nova_key_to_doom_key(keyUp->key));
            }
            if (auto mouseMove = dynamic_cast<Nova::MouseMoveEvent*>(event)) {
                doom_mouse_move(lastMouseX - mouseMove->x, lastMouseY - mouseMove->y);
                lastMouseX = mouseMove->x;
                lastMouseY = mouseMove->y;
            }
        }
        
        Flux::Info("Frame: {}", i);
        i++;

        Rune::Clear(1, 0, 1, 1);  // Magenta clear color
        Rune::PreSetupFrame();
        Rune::SetupFrame();

        doom_update();
    
        const unsigned char* framebuffer = doom_get_framebuffer(4 /* RGBA */);

        texture->Update(WIDTH, HEIGHT, 4 * WIDTH, (void*)framebuffer, Rune::SamplingMode::Nearest);
        
        batch->Begin();
        batch->DrawImageRect(0, 0, WIDTH * SCALE, HEIGHT * SCALE, 1, 1, 1, 0, 0, WIDTH, HEIGHT, WIDTH, HEIGHT, 0);
        batch->End();

        Rune::FinishFrame();
    }

    delete texture;
    delete batch;

    ma_device_uninit(&device);
    
    Flux::Info("Loop exited after {} iterations", i);
    return 0;
}