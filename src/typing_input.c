/*
   typing_input.c:

   Shared SDL3 text-input lifecycle, UTF-8 decoding, modifier filtering,
   and Indic Unicode normalization/matching helpers for Tux Typing.

   Copyright 2026.
   Tux Typing is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.
*/

#include "typing_input.h"
#include <string.h>
#include <wctype.h>
#ifdef _WIN32
#include <windows.h>
#endif

static SDL_Window *g_window = NULL;
static bool g_session_active = false;
static bool g_suspended = false;
static bool g_braille_active = false;
static bool g_has_area = false;
static SDL_Rect g_input_area = {0, 0, 0, 0};

static bool g_keymap_enabled = false;
static bool g_keymap_remap_alpha = false;
static bool g_keymap_is_greek = false;
static TuxInput_LatinMapFn g_keymap_lookup = NULL;
static bool g_os_native_nonlatin_seen = false;
static int g_pending_greek_dead = 0; /* 0 = none, 1 = acute (´), 2 = dialytika (¨) */

static void sync_sdl_text_input(void)
{
    if (!g_window)
        return;

    bool want_active = g_session_active && !g_suspended && !g_braille_active;
    if (want_active)
    {
        if (!SDL_TextInputActive(g_window))
            SDL_StartTextInput(g_window);
        if (g_has_area)
            SDL_SetTextInputArea(g_window, &g_input_area, 0);
    }
    else
    {
        if (SDL_TextInputActive(g_window))
        {
            SDL_ClearComposition(g_window);
            SDL_StopTextInput(g_window);
        }
    }
}

void TuxInput_BeginSession(SDL_Window *window, const SDL_Rect *area, bool braille_active)
{
    g_window = window;
    g_session_active = true;
    g_suspended = false;
    g_braille_active = braille_active;
    g_os_native_nonlatin_seen = false;
    g_pending_greek_dead = 0;
    if (area)
    {
        g_input_area = *area;
        g_has_area = true;
    }
    else
    {
        g_has_area = false;
    }

    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
    sync_sdl_text_input();
}

void TuxInput_EndSession(void)
{
    g_session_active = false;
    g_suspended = false;
    g_has_area = false;
    sync_sdl_text_input();
    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
    g_window = NULL;
}

void TuxInput_SetInputArea(const SDL_Rect *area)
{
    if (area)
    {
        g_input_area = *area;
        g_has_area = true;
    }
    else
    {
        g_has_area = false;
    }
    if (g_window && SDL_TextInputActive(g_window) && g_has_area)
        SDL_SetTextInputArea(g_window, &g_input_area, 0);
}

void TuxInput_SetBrailleMode(bool braille_active)
{
    g_braille_active = braille_active;
    sync_sdl_text_input();
    if (g_braille_active)
    {
        SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
        SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
    }
}

void TuxInput_Suspend(void)
{
    if (!g_session_active)
        return;
    g_suspended = true;
    sync_sdl_text_input();
    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
}

void TuxInput_Resume(bool braille_active)
{
    if (!g_session_active)
        return;
    g_suspended = false;
    g_braille_active = braille_active;
    SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
    SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
    sync_sdl_text_input();
}

bool TuxInput_IsSessionActive(void)
{
    return g_session_active;
}

bool TuxInput_IsModifierKey(SDL_Keycode key)
{
    switch (key)
    {
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_CAPSLOCK:
        case SDLK_MODE:
        case SDLK_NUMLOCKCLEAR:
        case SDLK_SCROLLLOCK:
            return true;
        default:
            return false;
    }
}

size_t TuxInput_DecodeUTF8(const char *utf8, wchar_t *out, size_t max_chars)
{
    size_t count = 0;

    if (!out || max_chars == 0)
        return 0;

    if (!utf8 || *utf8 == '\0')
    {
        out[0] = L'\0';
        return 0;
    }

    const char *p = utf8;
    size_t remaining = strlen(utf8);

    while (remaining > 0 && *p != '\0' && count + 1 < max_chars)
    {
        Uint32 cp = SDL_StepUTF8(&p, &remaining);
        if (cp == 0 || cp == SDL_INVALID_UNICODE_CODEPOINT)
            continue;

        if (cp <= 0xFFFFu)
        {
            out[count++] = (wchar_t)cp;
        }
        else if (sizeof(wchar_t) == 2)
        {
            if (count + 2 >= max_chars)
                break;
            Uint32 adjusted = cp - 0x10000u;
            out[count++] = (wchar_t)(0xD800u + (adjusted >> 10));
            out[count++] = (wchar_t)(0xDC00u + (adjusted & 0x3FFu));
        }
        else
        {
            out[count++] = (wchar_t)cp;
        }
    }

    out[count] = L'\0';
    return count;
}

void TuxInput_SetBuiltinKeymap(bool enabled,
                               bool remap_alpha,
                               bool is_greek,
                               TuxInput_LatinMapFn lookup_fn)
{
    g_keymap_enabled = enabled;
    g_keymap_remap_alpha = remap_alpha;
    g_keymap_is_greek = is_greek;
    g_keymap_lookup = lookup_fn;
    g_os_native_nonlatin_seen = false;
    g_pending_greek_dead = 0;
}

#ifdef _WIN32
static bool win_is_nonlatin_lang(WORD lang)
{
    switch (lang)
    {
        case 0x01: /* Arabic */
        case 0x02: /* Bulgarian */
        case 0x08: /* Greek */
        case 0x0D: /* Hebrew */
        case 0x11: /* Japanese */
        case 0x12: /* Korean */
        case 0x19: /* Russian */
        case 0x1E: /* Thai */
        case 0x20: /* Urdu */
        case 0x22: /* Ukrainian */
        case 0x23: /* Belarusian */
        case 0x29: /* Persian */
        case 0x2B: /* Armenian */
        case 0x39: /* Hindi */
        case 0x45: /* Bengali */
        case 0x46: /* Punjabi */
        case 0x47: /* Gujarati */
        case 0x48: /* Oriya */
        case 0x49: /* Tamil */
        case 0x4A: /* Telugu */
        case 0x4B: /* Kannada */
        case 0x4C: /* Malayalam */
        case 0x4D: /* Assamese */
        case 0x4E: /* Marathi */
        case 0x61: /* Nepali */
            return true;
        default:
            return false;
    }
}
#endif

static wchar_t apply_greek_dead(int dead_type, wchar_t base)
{
    if (dead_type == 1) /* acute / tonos */
    {
        switch (base)
        {
            case 0x03B1: return 0x03AC; /* α -> ά */
            case 0x0391: return 0x0386; /* Α -> Ά */
            case 0x03B5: return 0x03AD; /* ε -> έ */
            case 0x0395: return 0x0388; /* Ε -> Έ */
            case 0x03B7: return 0x03AE; /* η -> ή */
            case 0x0397: return 0x0389; /* Η -> Ή */
            case 0x03B9: return 0x03AF; /* ι -> ί */
            case 0x0399: return 0x038A; /* Ι -> Ί */
            case 0x03BF: return 0x03CC; /* ο -> ό */
            case 0x039F: return 0x038C; /* Ο -> Ό */
            case 0x03C5: return 0x03CD; /* υ -> ύ */
            case 0x03A5: return 0x038E; /* Υ -> Ύ */
            case 0x03C9: return 0x03CE; /* ω -> ώ */
            case 0x03A9: return 0x038F; /* Ω -> Ώ */
            default:     return 0;
        }
    }
    else if (dead_type == 2) /* dialytika */
    {
        switch (base)
        {
            case 0x03B9: return 0x03CA; /* ι -> ϊ */
            case 0x0399: return 0x03AA; /* Ι -> Ϊ */
            case 0x03C5: return 0x03CB; /* υ -> ϋ */
            case 0x03A5: return 0x03AB; /* Υ -> Ϋ */
            default:     return 0;
        }
    }
    return 0;
}

size_t TuxInput_TranslateInput(const char *utf8, wchar_t *out, size_t max_chars)
{
    wchar_t raw[64];
    if (!out || max_chars == 0)
        return 0;

    size_t limit = max_chars < 64 ? max_chars : 64;
    size_t raw_len = TuxInput_DecodeUTF8(utf8, raw, limit);
    size_t out_len = 0;

    bool os_latin = true;
#ifdef _WIN32
    {
        HKL hkl = GetKeyboardLayout(0);
        WORD lang = PRIMARYLANGID(LOWORD((DWORD_PTR)hkl));
        if (win_is_nonlatin_lang(lang))
            os_latin = false;
    }
#endif

    for (size_t i = 0; i < raw_len && out_len + 1 < max_chars; i++)
    {
        wchar_t ch = raw[i];

        if (ch >= 0x80)
        {
            g_os_native_nonlatin_seen = true;
            if (g_pending_greek_dead != 0)
            {
                wchar_t comp = apply_greek_dead(g_pending_greek_dead, ch);
                int prev_dead = g_pending_greek_dead;
                g_pending_greek_dead = 0;
                if (comp != 0)
                {
                    out[out_len++] = comp;
                    continue;
                }
                if (out_len + 2 < max_chars)
                    out[out_len++] = (prev_dead == 1) ? 0x00B4 : 0x00A8;
            }
            out[out_len++] = ch;
            continue;
        }

        if (ch >= 0x21 && ch <= 0x7E && g_keymap_enabled && g_keymap_lookup && !g_braille_active)
        {
#ifndef _WIN32
            if (g_os_native_nonlatin_seen &&
                g_keymap_remap_alpha &&
                ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z')))
            {
                g_os_native_nonlatin_seen = false;
            }
            os_latin = !g_os_native_nonlatin_seen;
#endif
            if (os_latin)
            {
                if (g_keymap_is_greek && ch == L';')
                {
                    if (g_pending_greek_dead == 1)
                    {
                        g_pending_greek_dead = 0;
                        out[out_len++] = 0x00B4;
                    }
                    else
                    {
                        g_pending_greek_dead = 1;
                    }
                    continue;
                }

                wchar_t mapped = 0;
                if (g_keymap_lookup((char)ch, &mapped) && mapped != 0)
                {
                    bool is_ascii_alpha = ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z'));
                    if (g_keymap_remap_alpha || (!is_ascii_alpha && mapped >= 0x80))
                        ch = mapped;
                }
            }
        }

        if (g_pending_greek_dead != 0)
        {
            wchar_t comp = apply_greek_dead(g_pending_greek_dead, ch);
            int prev_dead = g_pending_greek_dead;
            g_pending_greek_dead = 0;
            if (comp != 0)
            {
                out[out_len++] = comp;
                continue;
            }
            if (out_len + 2 < max_chars)
                out[out_len++] = (prev_dead == 1) ? 0x00B4 : 0x00A8;
        }

        out[out_len++] = ch;
    }

    out[out_len] = L'\0';
    return out_len;
}

wchar_t TuxInput_FoldCase(wchar_t ch)
{
    if (ch >= L'a' && ch <= L'z')
        return ch - (L'a' - L'A');
    if (ch >= 0x00E0 && ch <= 0x00FE && ch != 0x00F7)
        return ch - 32;
    if (ch >= 0x0100 && ch <= 0x017E)
    {
        wchar_t up = (wchar_t)towupper((wint_t)ch);
        if (up != ch)
            return up;
        return (ch & 1) ? (ch - 1) : ch;
    }
    /* Greek */
    if (ch == 0x03C2) return 0x03A3; /* ς -> Σ */
    if (ch >= 0x03B1 && ch <= 0x03C9)
        return ch - 0x20;
    switch (ch)
    {
        case 0x03AC: return 0x0386; /* ά -> Ά */
        case 0x03AD: return 0x0388; /* έ -> Έ */
        case 0x03AE: return 0x0389; /* ή -> Ή */
        case 0x03AF: return 0x038A; /* ί -> Ί */
        case 0x03CC: return 0x038C; /* ό -> Ό */
        case 0x03CD: return 0x038E; /* ύ -> Ύ */
        case 0x03CE: return 0x038F; /* ώ -> Ώ */
        case 0x03CA: return 0x03AA; /* ϊ -> Ϊ */
        case 0x03CB: return 0x03AB; /* ϋ -> Ϋ */
        default: break;
    }
    /* Cyrillic (Russian, Ukrainian, Belarusian, Bulgarian) */
    if (ch >= 0x0430 && ch <= 0x044F)
        return ch - 0x20;
    if (ch >= 0x0450 && ch <= 0x045F)
        return ch - 0x50;
    if (ch == 0x0491)
        return 0x0490; /* ґ -> Ґ */
    /* Armenian */
    if (ch >= 0x0561 && ch <= 0x0586)
        return ch - 0x30;
    return ch;
}

void TuxInput_StripTrailingCRLF(char *str)
{
    if (!str)
        return;
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\r' || str[len - 1] == '\n'))
        str[--len] = '\0';
}

void TuxInput_StripTrailingCRLF_w(wchar_t *wstr)
{
    if (!wstr)
        return;
    size_t len = wcslen(wstr);
    while (len > 0 && (wstr[len - 1] == L'\r' || wstr[len - 1] == L'\n'))
        wstr[--len] = L'\0';
}

void TuxInput_NormalizeTarget_w(wchar_t *wstr)
{
    if (!wstr)
        return;

    size_t r = 0;
    size_t w = 0;

    while (wstr[r] != L'\0')
    {
        /* Fix visually split Malayalam vowels sometimes encoded as two codepoints */
        if (wstr[r] == 0x0D12 && wstr[r + 1] == 0x0D3E) /* ഒ + ാ -> ഓ */
        {
            wstr[w++] = 0x0D13;
            r += 2;
            continue;
        }
        if (wstr[r] == 0x0D12 && (wstr[r + 1] == 0x0D57 || wstr[r + 1] == 0x0D4C)) /* ഒ + ൗ/ൌ -> ഔ */
        {
            wstr[w++] = 0x0D14;
            r += 2;
            continue;
        }
        if (wstr[r] == 0x0D0E && wstr[r + 1] == 0x0D46) /* എ + െ -> ഐ */
        {
            wstr[w++] = 0x0D10;
            r += 2;
            continue;
        }
        if (wstr[r] == 0x0D09 && wstr[r + 1] == 0x0D57) /* ഉ + ൗ -> ഊ */
        {
            wstr[w++] = 0x0D0A;
            r += 2;
            continue;
        }
        if (wstr[r] == 0x0D07 && wstr[r + 1] == 0x0D57) /* ഇ + ൗ -> ഈ */
        {
            wstr[w++] = 0x0D08;
            r += 2;
            continue;
        }

        /* Drop malformed stray ZWJ runs that do not follow Malayalam virama (്) */
        if (wstr[r] == 0x200D)
        {
            bool after_virama = (w > 0 && wstr[w - 1] == 0x0D4D);
            if (!after_virama)
            {
                r++;
                continue;
            }
            /* Also collapse duplicate consecutive ZWJ after virama (keeps Braille valid) */
            wstr[w++] = wstr[r++];
            while (wstr[r] == 0x200D)
                r++;
            continue;
        }

        wstr[w++] = wstr[r++];
    }

    wstr[w] = L'\0';
}

wchar_t TuxInput_ZwjChilluToAtomic(wchar_t base_consonant)
{
    switch (base_consonant)
    {
        case 0x0D23: return 0x0D7A; /* ണ + ് + ZWJ -> ൺ */
        case 0x0D28: return 0x0D7B; /* ന + ് + ZWJ -> ൻ */
        case 0x0D30:                /* ര + ് + ZWJ -> ർ */
        case 0x0D31: return 0x0D7C; /* റ + ് + ZWJ -> ർ */
        case 0x0D32: return 0x0D7D; /* ല + ് + ZWJ -> ൽ */
        case 0x0D33: return 0x0D7E; /* ള + ് + ZWJ -> ൾ */
        default:     return 0;
    }
}

static wchar_t precomposed_nukta_to_base(wchar_t ch, wchar_t *nukta_mark)
{
    wchar_t mark = 0x093C;
    wchar_t base = 0;
    switch (ch)
    {
        /* Devanagari */
        case 0x0958: base = 0x0915; break; /* क़ -> क + ़ */
        case 0x0959: base = 0x0916; break; /* ख़ -> ख + ़ */
        case 0x095A: base = 0x0917; break; /* ग़ -> ग + ़ */
        case 0x095B: base = 0x091C; break; /* ज़ -> ज + ़ */
        case 0x095C: base = 0x0921; break; /* ड़ -> ड + ़ */
        case 0x095D: base = 0x0922; break; /* ढ़ -> ढ + ़ */
        case 0x095E: base = 0x092B; break; /* फ़ -> फ + ़ */
        case 0x095F: base = 0x092F; break; /* य़ -> य + ़ */
        /* Bengali / Assamese */
        case 0x09DC: base = 0x09A1; mark = 0x09BC; break; /* ড় -> ড + ় */
        case 0x09DD: base = 0x09A2; mark = 0x09BC; break; /* ঢ় -> ঢ + ় */
        case 0x09DF: base = 0x09AF; mark = 0x09BC; break; /* য় -> য + ় */
        /* Gurmukhi / Punjabi */
        case 0x0A33: base = 0x0A32; mark = 0x0A3C; break; /* ਲ਼ -> ਲ + ਼ */
        case 0x0A36: base = 0x0A38; mark = 0x0A3C; break; /* ਸ਼ -> ਸ + ਼ */
        case 0x0A59: base = 0x0A16; mark = 0x0A3C; break; /* ਖ਼ -> ਖ + ਼ */
        case 0x0A5A: base = 0x0A17; mark = 0x0A3C; break; /* ਗ਼ -> ਗ + ਼ */
        case 0x0A5B: base = 0x0A1C; mark = 0x0A3C; break; /* ਜ਼ -> ਜ + ਼ */
        case 0x0A5E: base = 0x0A2B; mark = 0x0A3C; break; /* ਫ਼ -> ਫ + ਼ */
        default:     base = 0; break;
    }
    if (nukta_mark)
        *nukta_mark = mark;
    return base;
}

bool TuxInput_MatchTarget(const wchar_t *target,
                          size_t cursor,
                          wchar_t typed_char,
                          bool braille_active,
                          size_t *advance)
{
    if (!target || target[cursor] == L'\0')
        return false;

    if (target[cursor] == typed_char)
    {
        if (advance)
            *advance = 1;
        return true;
    }

    if (!braille_active)
    {
        wchar_t expected_atomic = TuxInput_ZwjChilluToAtomic(target[cursor]);
        if (expected_atomic != 0 &&
            target[cursor + 1] == 0x0D4D &&
            target[cursor + 2] == 0x200D &&
            typed_char == expected_atomic)
        {
            if (advance)
                *advance = 3;
            return true;
        }

        wchar_t nukta_mark = 0;
        wchar_t nukta_base = precomposed_nukta_to_base(typed_char, &nukta_mark);
        if (nukta_base != 0 &&
            target[cursor] == nukta_base &&
            target[cursor + 1] == nukta_mark)
        {
            if (advance)
                *advance = 2;
            return true;
        }
    }

    return false;
}
