/*
   braille.c:

   Description: Functions for loading the Braille map (UTF-8 safe) and
                normalising key-chord order before dictionary lookup.

   Copyright 2013, 2026.
   Author: Nalin.x.Linux < Nalin.x.Linux@gmail.com >
*/

#include "globals.h"
#include "braille.h"
#include "typing_input.h"
#include <string.h>
#include <wctype.h>

void arrange_in_order(wchar_t *disorder)
{
    static const wchar_t order[] = L"fdsjkl";
    wchar_t temp[BRAILLE_MAP_MAX];
    int iter = 0, i, j, len;

    if (!disorder)
        return;

    wcsncpy(temp, disorder, BRAILLE_MAP_MAX - 1);
    temp[BRAILLE_MAP_MAX - 1] = L'\0';

    len = (int)wcslen(temp);
    disorder[0] = L'\0';

    for (i = 0; i < 6; i++)
    {
        for (j = 0; j < len; j++)
        {
            if (order[i] == temp[j] && iter < BRAILLE_MAP_MAX - 1)
            {
                disorder[iter++] = order[i];
                break; /* deduplicate identical dot key */
            }
        }
    }
    disorder[iter] = L'\0';
}

static size_t split_utf8_tokens(char *line, char *tokens[4])
{
    size_t count = 0;
    char *p = line;

    while (*p != '\0' && count < 4)
    {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
            p++;
        if (*p == '\0')
            break;
        tokens[count++] = p;
        while (*p != '\0' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n')
            p++;
        if (*p != '\0')
            *p++ = '\0';
    }
    return count;
}

int braille_language_loader(const char *language)
{
    int iter = 0;
    FILE *fp = NULL;
    char file[FNLEN * 2 + 16];
    char raw_line[512];

    if (!language || language[0] == '\0')
        return 0;

    snprintf(file, sizeof(file), "%s/braille/%s",
             settings.default_data_path, language);
    fp = fopen(file, "rb");
    if (fp == NULL)
    {
        DEBUGCODE { fprintf(stderr, "braille_language_loader: couldn't open '%s'\n", file); }
        return 0;
    }

    /* Always clear previous language / numerical entries before loading */
    memset(braille_key_value_map, 0, sizeof(braille_key_value_map));

    while (iter < BRAILLE_MAP_MAX && fgets(raw_line, sizeof(raw_line), fp) != NULL)
    {
        char *p = raw_line;
        /* Strip UTF-8 BOM if present on line 1 */
        if ((unsigned char)p[0] == 0xEF &&
            (unsigned char)p[1] == 0xBB &&
            (unsigned char)p[2] == 0xBF)
        {
            p += 3;
        }

        char *tokens[4] = {NULL, NULL, NULL, NULL};
        size_t fields = split_utf8_tokens(p, tokens);

        if (fields == 4)
        {
            TuxInput_DecodeUTF8(tokens[0], braille_key_value_map[iter].key, 100);
            TuxInput_DecodeUTF8(tokens[1], braille_key_value_map[iter].value_begin, 100);
            TuxInput_DecodeUTF8(tokens[2], braille_key_value_map[iter].value_middle, 100);
            TuxInput_DecodeUTF8(tokens[3], braille_key_value_map[iter].value_end, 100);
            if (braille_key_value_map[iter].key[0] != L'\0')
                iter++;
        }
        else if (fields == 2)
        {
            TuxInput_DecodeUTF8(tokens[0], braille_key_value_map[iter].key, 100);
            TuxInput_DecodeUTF8(tokens[1], braille_key_value_map[iter].value_begin, 100);
            wcscpy(braille_key_value_map[iter].value_middle, braille_key_value_map[iter].value_begin);
            wcscpy(braille_key_value_map[iter].value_end,    braille_key_value_map[iter].value_begin);
            if (braille_key_value_map[iter].key[0] != L'\0')
                iter++;
        }
    }

    fclose(fp);
    return (iter > 0) ? 1 : 0;
}

int braille_load_theme_map(const char *theme_name, int use_english)
{
    char file_name[128];

    if (use_english || !theme_name || theme_name[0] == '\0')
        return braille_language_loader("english.txt");

    snprintf(file_name, sizeof(file_name), "%s.txt", theme_name);
    if (braille_language_loader(file_name))
        return 1;

    /* Script-shared and Latin-language fallbacks */
    if (strcmp(theme_name, "marathi") == 0 || strcmp(theme_name, "nepali") == 0)
        return braille_language_loader("hindi.txt");

    if (strcmp(theme_name, "spanish") == 0 || strcmp(theme_name, "asturian") == 0)
        return braille_language_loader("espanol.txt");

    /* Any remaining theme whose keyboard uses Latin script falls back to English Braille */
    if (strcmp(theme_name, "russian") != 0 &&
        strcmp(theme_name, "ukrainian") != 0 &&
        strcmp(theme_name, "belarussian") != 0 &&
        strcmp(theme_name, "bulgarian") != 0 &&
        strcmp(theme_name, "greek") != 0 &&
        strcmp(theme_name, "hebrew") != 0 &&
        strcmp(theme_name, "korean") != 0 &&
        strcmp(theme_name, "thai") != 0)
    {
        return braille_language_loader("english.txt");
    }

    return 0;
}

int braille_find_entry(wchar_t target_ch, int use_english, int *out_pos)
{
    int i;
    int pass;
    wchar_t folded;

    (void)use_english;
    if (target_ch == L'\0')
        return -1;

    folded = TuxInput_FoldCase(target_ch);

    for (pass = 0; pass < 2; pass++)
    {
        for (i = 0; i < BRAILLE_MAP_MAX; i++)
        {
            wchar_t vb = braille_key_value_map[i].value_begin[0];
            wchar_t vm = braille_key_value_map[i].value_middle[0];
            wchar_t ve = braille_key_value_map[i].value_end[0];
            int match_b, match_m, match_e;

            if (braille_key_value_map[i].key[0] == L'\0')
                break;

            if (pass == 0)
            {
                match_b = (vb == target_ch);
                match_m = (vm == target_ch);
                match_e = (ve == target_ch);
            }
            else
            {
                match_b = (vb != L'\0' && TuxInput_FoldCase(vb) == folded);
                match_m = (vm != L'\0' && TuxInput_FoldCase(vm) == folded);
                match_e = (ve != L'\0' && TuxInput_FoldCase(ve) == folded);
            }

            if (match_b || match_m || match_e)
            {
                if (out_pos)
                {
                    if (match_b)
                        *out_pos = 0;
                    else if (match_m)
                        *out_pos = 1;
                    else
                        *out_pos = 2;
                }
                return i;
            }
        }
    }
    return -1;
}
