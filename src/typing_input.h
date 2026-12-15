/*
   typing_input.h:

   Shared SDL3 text-input lifecycle, UTF-8 decoding, modifier filtering,
   and Indic Unicode normalization/matching helpers for Tux Typing.

   Copyright 2026.
   Tux Typing is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 3 of the License, or
   (at your option) any later version.
*/

#ifndef TYPING_INPUT_H
#define TYPING_INPUT_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

/**
 * Begin an active typing session on the given SDL window.
 * Starts SDL text input unless Braille chord mode is active.
 */
void TuxInput_BeginSession(SDL_Window *window, const SDL_Rect *area, bool braille_active);

/**
 * End the active typing session, stopping SDL text input and flushing
 * any pending text/editing events.
 */
void TuxInput_EndSession(void);

/**
 * Update the IME candidate area while a typing session is active.
 */
void TuxInput_SetInputArea(const SDL_Rect *area);

/**
 * Synchronize SDL text input state when Braille mode is toggled.
 */
void TuxInput_SetBrailleMode(bool braille_active);

/**
 * Temporarily suspend text input (e.g. while Pause() menu is open).
 */
void TuxInput_Suspend(void);

/**
 * Resume text input after Pause() closes, draining any stale events and
 * re-synchronizing with current Braille state.
 */
void TuxInput_Resume(bool braille_active);

/**
 * Return true if a typing session is currently active (even if suspended).
 */
bool TuxInput_IsSessionActive(void);

/**
 * Return true if key is a keyboard modifier or lock key that should never
 * be counted as a typing error (e.g. Shift, Ctrl, Alt, Super/Win, CapsLock).
 */
bool TuxInput_IsModifierKey(SDL_Keycode key);

/**
 * Optional callback mapping a printable ASCII character ('!'..'~') from an
 * English/Latin keyboard to the active theme's Unicode character.
 */
typedef bool (*TuxInput_LatinMapFn)(char latin_char, wchar_t *out_unicode);

/**
 * Configure the built-in virtual keyboard mapper for the active theme.
 * - enabled: true for non-English themes when an in-game keymap is desired.
 * - remap_alpha: true when the theme remaps ASCII letters 'a'..'z' / 'A'..'Z'
 *   to another script (e.g. Malayalam, Tamil, Hindi, Russian, Greek, Thai).
 * - is_greek: true to enable Greek tonos/dialytika dead-key composition on ';'.
 */
void TuxInput_SetBuiltinKeymap(bool enabled,
                               bool remap_alpha,
                               bool is_greek,
                               TuxInput_LatinMapFn lookup_fn);

/**
 * Decode a UTF-8 SDL_EVENT_TEXT_INPUT payload into wide characters using
 * SDL3's SDL_StepUTF8(). Handles multi-codepoint IME/phonetic commits and
 * UTF-16 surrogate pairs when sizeof(wchar_t) == 2.
 * Returns the number of wchar_t elements written (excluding trailing NUL).
 */
size_t TuxInput_DecodeUTF8(const char *utf8, wchar_t *out, size_t max_chars);

/**
 * Decode UTF-8 SDL_EVENT_TEXT_INPUT text and, if a non-Latin/built-in theme
 * keymap is active and the OS delivered printable ASCII from a Latin layout,
 * translate keys via the theme's keymap seamlessly in-game.
 */
size_t TuxInput_TranslateInput(const char *utf8, wchar_t *out, size_t max_chars);

/**
 * Case-fold ASCII/Latin characters cleanly for case-insensitive arcade
 * modes (Fish Cascade, Comet Zap) while leaving non-Latin scripts intact.
 */
wchar_t TuxInput_FoldCase(wchar_t ch);

/**
 * Strip trailing CR/LF characters from narrow or wide lines loaded from
 * theme files so CRLF files on Windows never leave stray '\r' tokens.
 */
void TuxInput_StripTrailingCRLF(char *str);
void TuxInput_StripTrailingCRLF_w(wchar_t *wstr);

/**
 * Normalize loaded Malayalam target strings in-place (clean stray double
 * ZWJ sequences and split-vowel encoding like ഒ+ാ -> ഓ) without altering
 * valid ZWJ Chillu sequences used by Braille mode.
 */
void TuxInput_NormalizeTarget_w(wchar_t *wstr);

/**
 * Return the Unicode 5.1+ atomic Malayalam Chillu corresponding to a legacy
 * consonant+virama+ZWJ base consonant, or 0 if not applicable.
 */
wchar_t TuxInput_ZwjChilluToAtomic(wchar_t base_consonant);

/**
 * Match a single incoming wide character against target[cursor].
 * When braille_active is false, also accepts a modern atomic Malayalam Chillu
 * (ൺ, ൻ, ർ, ൽ, ൾ) when target[cursor..cursor+2] contains the equivalent
 * legacy 3-codepoint sequence (Consonant + ് + U+200D).
 * On match, sets *advance to the number of target wchar_t codepoints consumed
 * (1 or 3) and returns true.
 */
bool TuxInput_MatchTarget(const wchar_t *target,
                          size_t cursor,
                          wchar_t typed_char,
                          bool braille_active,
                          size_t *advance);

#endif /* TYPING_INPUT_H */
