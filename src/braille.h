/*
   braille.h:

   Declarations for Braille chord-input support:
     - braille dictionary map loader with language fallback
     - key-combination ordering and dot-pattern helpers

   Copyright 2013, 2026.
   Author: Nalin.x.Linux < Nalin.x.Linux@gmail.com >
*/

#ifndef BRAILLE_H
#define BRAILLE_H

#include <wchar.h>

/* Maximum entries in the braille key->value dictionary (matches array size
 * declared in globals.h / defined in globals.c). */
#define BRAILLE_MAP_MAX 100

/* Normalise a disordered Braille key-chord to the canonical
 * fdsjkl order before looking it up in the dictionary. */
void arrange_in_order(wchar_t *disorder);

/* Load a per-language Braille key->character map from
 * <default_data_path>/braille/<language> using UTF-8 decoding.
 * Returns 1 on success, 0 if the file cannot be opened or has no entries. */
int braille_language_loader(const char *language);

/* Load the Braille map matching theme_name (or english.txt if use_english),
 * falling back cleanly across shared scripts (e.g. Devanagari, Latin).
 * Returns 1 if a map was loaded, 0 if unavailable. */
int braille_load_theme_map(const char *theme_name, int use_english);

/* Find the braille_key_value_map index for target_ch (-1 if not found).
 * Also updates *out_pos (0=begin, 1=middle, 2=end) when out_pos is non-NULL. */
int braille_find_entry(wchar_t target_ch, int use_english, int *out_pos);

#endif /* BRAILLE_H */
