/**************************************************************************
practice.c 
-  description: practice module
-------------------
begin                : Friday Jan 25, 2003
copyright            : (C) 2003 by Jesse Andrews
email                : jdandr2@uky.edu

Revised extensively: 2007 and 2008
David Bruce <davidstuartbruce@gmail.com>
Revised extensively: 2008
Sreyas Kurumanghat <k.sreyas@gmail.com>
***************************************************************************/

/***************************************************************************
*                                                                         *
*   This program is free software; you can redistribute it and/or modify  *
*   it under the terms of the GNU General Public License as published by  *
*   the Free Software Foundation; either version 2 of the License, or     *
*   (at your option) any later version.                                   *
*                                                                         *
***************************************************************************/

#include <wctype.h>
#include <ctype.h>
#include "globals.h"
#include "funcs.h"
#include "SDL_extras.h"
#include "convert_utf.h"
#include "typing_input.h"
#include "braille.h"

#define MAX_PHRASES 256
#define MAX_PHRASE_LENGTH 256
#define MAX_WRAP_LINES 10
#define TEXT_HEIGHT 28
#define SPRITE_FRAME_TIME 200
/* "Local globals" for practice.c */
static int fontsize = 0;
static int medfontsize = 0;
static int bigfontsize = 0;

/* Surfaces for things we want to pre-render: */
static SDL_Surface* hands = NULL;
static SDL_Surface* hand_shift[3] = {NULL};
static SDL_Surface* keyboard = NULL;
static SDL_Surface* keypress1 = NULL;
static SDL_Surface* keypress2 = NULL;
static SDL_Surface* hand[11] = {NULL};
static SDL_Surface* braille_hand[65] = {NULL};
static sprite* tux_stand = NULL;
static sprite* tux_win = NULL;
static SDL_Surface* time_label_srfc = NULL;
static SDL_Surface* chars_label_srfc = NULL;
static SDL_Surface* cpm_label_srfc = NULL;
static SDL_Surface* wpm_label_srfc = NULL;
static SDL_Surface* errors_label_srfc = NULL;
static SDL_Surface* accuracy_label_srfc = NULL;


static wchar_t phrases[MAX_PHRASES][MAX_PHRASE_LENGTH];
static Mix_Chunk* wrong = NULL;
static Mix_Chunk* cheer = NULL;
static Mix_Chunk* snd_ok = NULL;


static int phrase_draw_width = 0; /* How wide before text needs wrapping */
static int num_phrases = 0;


/* Locations for blitting  */

/* Three main areas within window: */
static SDL_Rect left_pane;
static SDL_Rect top_pane;
static SDL_Rect bottom_pane;

/* Locations within left pane: */
static SDL_Rect tux_loc;
static SDL_Rect time_label;
static SDL_Rect time_rect;
static SDL_Rect chars_typed_label;
static SDL_Rect chars_typed_rect;
static SDL_Rect cpm_label;
static SDL_Rect cpm_rect;
static SDL_Rect wpm_label;
static SDL_Rect wpm_rect;
static SDL_Rect errors_label;
static SDL_Rect errors_rect;
static SDL_Rect accuracy_label;
static SDL_Rect accuracy_rect;

/* Locations within top pane: */
static SDL_Rect phr_text_rect;
static SDL_Rect user_text_rect;

/* Locations within bottom pane: */
static SDL_Rect hand_loc;
static SDL_Rect nextletter_rect;
//static SDL_Rect letter_loc;
static SDL_Rect keyboard_loc;


/*local function prototypes: */
static int load_phrases(const char* phrase_file);
static int find_next_wrap(const wchar_t* wstr, int font_size, int width);
static void recalc_positions(void);
static void calc_font_sizes(void);
static int create_labels(void);
static void update_stats_surfaces(const char* time_str, const char* chars_typed_str,
                                  const char* cpm_str, const char* wpm_str,
                                  const char* errors_str, const char* accuracy_str);
static void draw_user_feedback_line(const wchar_t* confirmed_line, int confirmed_len,
                                    const char* ime_suffix_utf8, const SDL_Color* suffix_col);
static void display_next_letter(const wchar_t* str, Uint16 index);
static wchar_t get_effective_target_char(const wchar_t *str, size_t index);
static void sync_braille_letter_pos(const wchar_t *phrase, int idx);
static void say_practice_word_cue(int cur_phrase, int cursor, int include_word);
static int practice_load_media(void);
static void practice_unload_media(void);
//static void show(char t);
SDL_Surface* GetKeypress1(int index);
SDL_Surface* GetKeypress2(int index);
SDL_Surface* GetWrongKeypress(int index);
static void print_load_results(void);
static void set_hand(int cursor,int cur_phrase);
wchar_t *get_next_word_letters(int cur_phrase,int cursor,int till_next_space);
wchar_t *get_next_word(int cur_phrase,int cursor);

//Braille Variable
int braille_letter_pos;

/************************************************************************/
/*                                                                      */ 
/*         "Public" functions (callable throughout program)             */
/*                                                                      */
/************************************************************************/





/*  --------  This is the main function for the 'Practice' activity. ------ */
int Phrases(wchar_t* pphrase )
{
  /* FIXME make variable names more descriptive */
  Uint32 start = 0, a = 0, tuxtime = 0;
  int quit = 0,
      i = 0,
      cursor = 0,
      wrap_pt = 0,
      prev_wrap = 0,
      total = 0,
      state = 0;
  int once_only = 0;
  int correct_chars = 0;
  int wrong_chars = 0;
  float accuracy = 0;
  int cur_phrase = 0;
  int keytimes[MAX_PHRASE_LENGTH] = {0};
  char time_str[20];
  char chars_typed_str[20];
  char cpm_str[20];
  char wpm_str[20];
  char errors_str[20];
  char accuracy_str[20];
  wchar_t tts_temp[1000];
  int len,iter;
  SDL_Surface* tmpsurf = NULL;

  //Braille Variables
  wchar_t pressed_letters[1000];
  int braille_iter;
  int braille_capital = 0;
  int braille_numbers = 0;
  braille_letter_pos = 0;

	//Moved by N.x.L
	int key;
	wchar_t tmp;
  int shift_pressed = 0;
  int ascii_mismatch_streak = 0;
  int layout_hint_spoken = 0;
  int last_disp_phrase = -1;
  int last_disp_cursor = -1;
  int last_disp_braille = -1;

  /* Load all needed graphics, strings, sounds.... */
  if (!practice_load_media())
  {
    fprintf(stderr, "Phrases() - practice_load_media() failed, returning.\n\n");
    return 0;
  }

  /* If we got a phrase string arg, use it, otherwise we */
  /* load practice phrases from  the default file:       */
  if (pphrase != NULL
    && wcslen(pphrase) > 0)
  {
    wcsncpy(phrases[0], pphrase, MAX_PHRASE_LENGTH - 1);
    phrases[0][MAX_PHRASE_LENGTH - 1] = L'\0';
    TuxInput_StripTrailingCRLF_w(phrases[0]);
    TuxInput_NormalizeTarget_w(phrases[0]);
    num_phrases = 1;
    once_only = 1;
  }
  else
  {
    num_phrases = load_phrases("phrases.txt");
    
  }
  if (num_phrases <= 0)
  {
    fprintf(stderr, "Phrases() - no phrases loaded, returning.\n");
    practice_unload_media();
    return 0;
  }
  /* Set up positions for blitting: */
  recalc_positions();
  
  TuxInput_BeginSession(T4K_GetWindow(), &user_text_rect, settings.braille != 0);
  start = tuxtime = SDL_GetTicks();
  /* Begin main event loop for "Practice" activity:  -------- */
  do
  {
    Uint64 frame_start = SDL_GetTicks();
    int screen_dirty = 0;
    int force_next_letter = 0;

    switch (state)
    {
      /* state = 0 means the phrase has changed and we need to reset      */
      /* all the variables related to progress of this phrase; we also    */
      /* need a complete redraw (state = 1)                               */
      case 0:
       /* reset other variables related to progress within phrase: */
        for (i = 0; i < MAX_PHRASE_LENGTH; i++)
          keytimes[i] = 0;
        time_str[0] = '\0';
        chars_typed_str[0] = '\0';
        cpm_str[0] = '\0';
        wpm_str[0] = '\0';
        errors_str[0] = '\0';
        accuracy_str[0] = '\0';
        total = 0;
        cursor = 0;
        wrap_pt = 0;
        prev_wrap = 0;
        correct_chars = 0;
        wrong_chars = 0;
        		
		  //Inetialising braille variables
		  braille_iter = 0;
		  pressed_letters[braille_iter] = L'\0';
		  ascii_mismatch_streak = 0;
			
      /* No 'break;' so we drop through to do case 1 as well : */

      /* state == 1 means complete redraw needed                          */
      /* If we do this without the case 0 resets, it means the wrap point */
      /* has changed and the text needs redrawing, or that the screen     */
      /* size has changed:                                                */
      case 1:
        /* Draw bkgd before we start */
        /* NOTE the keyboard and hands will get drawn when we drop through to case 2: */
        SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL);
        /* Note - the validity of all these surfaces is tested */
        /* in Practice_Load_Media(), so we should be safe.     */

        /* Draw Tux:   */
        SDL_BlitSurface(tux_stand->frame[tux_stand->cur], NULL, screen, &tux_loc);
        /* Draw all the labels for the typing stats: */
        SDL_BlitSurface(time_label_srfc, NULL, screen, &time_label);
        SDL_BlitSurface(chars_label_srfc, NULL, screen, &chars_typed_label);
        SDL_BlitSurface(cpm_label_srfc, NULL, screen, &cpm_label);
        SDL_BlitSurface(wpm_label_srfc, NULL, screen, &wpm_label);
        SDL_BlitSurface(errors_label_srfc, NULL, screen, &errors_label);
        SDL_BlitSurface(accuracy_label_srfc, NULL, screen, &accuracy_label);

		
        /* Find wrapping point: */
        wrap_pt = find_next_wrap(&phrases[cur_phrase][prev_wrap],
                                  medfontsize, phrase_draw_width);

        /* Draw the phrase to be typed up to the next wrapping point: */
        DEBUGCODE
        {
          wchar_t buf[200];
          wcsncpy(buf, &phrases[cur_phrase][prev_wrap], wrap_pt + 1); 
          buf[wrap_pt + 1]= '\0';
          fprintf(stderr, "wrap_pt = %d\t cursor = %d\t prev_wrap = %d\n",
                          wrap_pt, cursor, prev_wrap);
          fprintf(stderr, "Phrase to be typed is: %S\n", buf);
        }

        tmpsurf = BlackOutline_w(&phrases[cur_phrase][prev_wrap],
                                  medfontsize, &white, wrap_pt + 1);

        if (tmpsurf)
        {
          SDL_BlitSurface(tmpsurf, NULL, screen, &phr_text_rect);
          SDL_FreeSurface(tmpsurf);
          tmpsurf = NULL;
        }

        /* Draw the text the player has typed so far: */

        tmpsurf = BlackOutline_w(&phrases[cur_phrase][prev_wrap],
                                  medfontsize, &white,
                                  cursor - prev_wrap);

        DEBUGCODE
        {
          wchar_t buf[200];
          wcsncpy(buf, &phrases[cur_phrase][prev_wrap], cursor - prev_wrap); 
          buf[cursor - prev_wrap]= '\0';
          fprintf(stderr, "wrap_pt = %d\t cursor = %d\t prev_wrap = %d\n",
                          wrap_pt, cursor, prev_wrap);
          fprintf(stderr, "Text typed so far is: %S\n", buf);
        }

        if (tmpsurf)
        {
          SDL_BlitSurface(tmpsurf, NULL, screen, &user_text_rect);
          SDL_FreeSurface(tmpsurf);
          tmpsurf = NULL;
        }

        /* Update timer: */
        tmpsurf = BlackOutline(time_str, fontsize, &white);
        if (tmpsurf)
        {
          SDL_BlitSurface(tmpsurf, NULL, screen, &time_rect);
          SDL_FreeSurface(tmpsurf);
          tmpsurf = NULL;
        }
        
        //Announce the word with re-draw
        /* Fix: Don't pass raw phrase wchar_t (contains literal spaces that TTS reads
         * aloud as the word "space"). Instead announce word + letter-by-letter spelling,
         * matching how cascade/comet mode announces words. */
        sync_braille_letter_pos(phrases[cur_phrase], cursor);
        force_next_letter = 1;
        screen_dirty = 1;
        say_practice_word_cue(cur_phrase, cursor, (pphrase == NULL) ? 1 : 0);
		
			
			
      /* state == 2 means user has pressed key, either correct or incorrect */
      case 2:
        start = SDL_GetTicks();
        SDL_BlitSurface(CurrentBkgd(), &hand_loc, screen, &hand_loc);
        SDL_BlitSurface(hands, NULL, screen, &hand_loc);
        SDL_BlitSurface(keyboard, NULL, screen, &keyboard_loc);
        screen_dirty = 1;

        state = 3;
        break;


      case 3: /* Wind up here the next time through the loop: */
              /* If no typing for 0.5 sec, display hint:      */
        if (SDL_GetTicks() - start > 500) 
        {
          set_hand(cursor,cur_phrase);
          screen_dirty = 1;
          state = 4;     
        }
        break;

      case 4:
        /* After 0.75 sec, hint starts flashing (alternating states 5 and 6 with delays) */
        if (SDL_GetTicks() - start > 750)
        {
          state = 5;
        }
        break;

      case 5:
        SDL_BlitSurface(CurrentBkgd(), &hand_loc, screen, &hand_loc);
        SDL_BlitSurface(hands, NULL, screen, &hand_loc);
        SDL_BlitSurface(keyboard, NULL, screen, &keyboard_loc);
        screen_dirty = 1;
        state = 14;
        break;

      case 6:
      {
        set_hand(cursor,cur_phrase);
        screen_dirty = 1;
        state = 13;
        break;
      }

      default:
        state -= 2; // this is to make the flashing slower

    }  /*  ----------- End of switch(state) statement-------------- */

    /* Redraw next-letter indicator only when cursor, phrase, mode, or full redraw changes */
    if (force_next_letter ||
        cur_phrase != last_disp_phrase ||
        cursor != last_disp_cursor ||
        settings.braille != last_disp_braille)
    {
      display_next_letter(phrases[cur_phrase], cursor);
      last_disp_phrase = cur_phrase;
      last_disp_cursor = cursor;
      last_disp_braille = settings.braille;
      screen_dirty = 1;
    }
    
	
    while  (SDL_PollEvent(&event))
    {
      wchar_t typed_chars[64];
      size_t typed_count = 0;

      if (event.type == SDL_EVENT_QUIT)
      {
        quit = 1;
        break;
      }
      else if (event.type == SDL_EVENT_KEY_DOWN)
      {
        bool handled_control = false;
        shift_pressed = (event.key.mod & SDL_KMOD_SHIFT) ? 1 : 0;

        switch (event.key.key)
        {
          case SDLK_ESCAPE:
            /* Announce game pause before opening menu */
            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", gettext("Game Paused."));

            if (Pause() == 1)
              quit = 1;
            else
            {
              /* Announce pause released when returning to game */
              T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", gettext("Pause Released!"));
            }
            state = 1;
            handled_control = true;
            break;

          case SDLK_F10:
            SwitchScreenMode();
            recalc_positions();
            create_labels();
            TuxInput_SetInputArea(&user_text_rect);
            state = 1;
            handled_control = true;
            break;

          case SDLK_F5:
            ToggleTTS();
            handled_control = true;
            break;

          case SDLK_F9:
            ToggleBraille();
            TuxInput_SetBrailleMode(settings.braille != 0);
            state = 1;
            handled_control = true;
            break;

          case SDLK_DOWN: /* practice next phrase in list */
            if (cur_phrase + 1 < num_phrases)
            {
              cur_phrase++;
              state = 0;
            }
            handled_control = true;
            break;

          case SDLK_UP: /* practice previous phrase in list */
            if (cur_phrase > 0)
            {
              cur_phrase--;
              state = 0;
            }
            handled_control = true;
            break;

          default:
            break;
        }

        if (handled_control || TuxInput_IsModifierKey(event.key.key))
          continue;

        /* Store Braille chord keys until key release when Braille mode is active */
        if (settings.braille && !event.key.repeat)
        {
          wchar_t dot = (wchar_t)(event.key.key & 0xFFFF);
          int dup = 0;
          int k_idx;
          for (k_idx = 0; k_idx < braille_iter; k_idx++)
          {
            if (pressed_letters[k_idx] == dot)
            {
              dup = 1;
              break;
            }
          }
          if (!dup && braille_iter < 63)
          {
            pressed_letters[braille_iter] = dot;
            braille_iter++;
            pressed_letters[braille_iter] = L'\0';
          }
        }
      }
      /* End of "if(event.type == SDL_EVENT_KEY_DOWN)" block -- */
      else if (event.type == SDL_EVENT_KEY_UP)
      {
        /* ----- SDL_EVENT_KEY_UP is Only for Braille Mode ------------- */
        if (settings.braille)
        {
          shift_pressed = 0;
          /* ---- g will make next letter capital ---------- */
          if (wcscmp(pressed_letters, L"g") == 0)
            braille_capital = 1;

          /* ---- ; will load punctuation/numerical list ---------- */
          if (wcscmp(pressed_letters, L";") == 0)
          {
            braille_language_loader("numerical.txt");
            braille_numbers = 1;
            braille_iter = 0;
            pressed_letters[0] = L'\0';
          }
          else if (wcscmp(pressed_letters, L" ") != 0)
          {
            /* ------ Check pressed_letters which is not space -------- */
            arrange_in_order(pressed_letters);
            if (wcscmp(pressed_letters, L"") != 0)
            {
              for (i = 0; i < BRAILLE_MAP_MAX; i++)
              {
                if (braille_key_value_map[i].key[0] == L'\0')
                  break;
                if (wcscmp(pressed_letters, braille_key_value_map[i].key) == 0)
                {
                  if (braille_letter_pos == 0)
                    tmp = braille_key_value_map[i].value_begin[0];
                  else if (braille_letter_pos == 1)
                    tmp = braille_key_value_map[i].value_middle[0];
                  else
                    tmp = braille_key_value_map[i].value_end[0];

                  if (braille_capital)
                  {
                    shift_pressed = 1;
                    braille_capital = 0;
                  }
                  if (shift_pressed)
                    tmp = (wchar_t)towupper((wint_t)tmp);

                  typed_chars[0] = tmp;
                  typed_count = 1;

                  if (braille_numbers)
                  {
                    braille_numbers = 0;
                    braille_load_theme_map(settings.theme_name, settings.use_english);
                  }
                  break;
                }
              }
            }

            /* --- Clearing the pressed_letters to prevent other events */
            braille_iter = 0;
            pressed_letters[braille_iter] = L'\0';
          }
          /* --------- Space is always space :) ----------------- */
          else
          {
            typed_chars[0] = L' ';
            typed_count = 1;
            braille_iter = 0;
            pressed_letters[braille_iter] = L'\0';
          }
        }
      }
      /* End of "if(event.type == SDL_EVENT_KEY_UP)" block -- */
      else if (event.type == SDL_EVENT_TEXT_EDITING)
      {
        if (!settings.braille && state != 0 && state != 1)
        {
          if (event.edit.text && event.edit.text[0] != '\0')
          {
            char preedit_msg[256];
            snprintf(preedit_msg, sizeof(preedit_msg), "[%s] (Use %s InScript)",
                     event.edit.text,
                     settings.theme_name[0] ? settings.theme_name : "language");
            draw_user_feedback_line(&phrases[cur_phrase][prev_wrap], cursor - prev_wrap,
                                    preedit_msg, &yellow);
          }
          else
          {
            draw_user_feedback_line(&phrases[cur_phrase][prev_wrap], cursor - prev_wrap,
                                    NULL, NULL);
          }
          T4K_PresentScreen();
        }
      }
      else if (event.type == SDL_EVENT_TEXT_INPUT)
      {
        if (!settings.braille)
          typed_count = TuxInput_TranslateInput(event.text.text, typed_chars, 64);
      }

      if (typed_count > 0 && state != 0 && state != 1)
      {
        for (size_t char_idx = 0; char_idx < typed_count && !quit && state != 0 && state != 1; char_idx++)
        {
          size_t match_advance = 0;
          tmp = typed_chars[char_idx];
          key = GetIndex(tmp);

          if (key != -1 && settings.use_english && tmp < 128)
            updatekeylist(key, (char)tmp);

        /* Record elapsed time for this keypress and update running total: */
        a = SDL_GetTicks();
        keytimes[cursor] = a - start;
        start = a;

        total += keytimes[cursor];
        sprintf(time_str, "%.2f %s", (float) total / 1000, _("sec"));
        sprintf(chars_typed_str, "%d", correct_chars);
        sprintf(cpm_str, "%.1f", (float) correct_chars /((float)total/60000));
        sprintf(wpm_str, "%.1f", (float) ((float) correct_chars/5) /((float) total/60000));
        sprintf(errors_str, "%d", wrong_chars);

        /* Calculate accuracy, avoiding divide-by-zero error: */
        if (correct_chars + wrong_chars == 0)
          accuracy = 1;
        else
          accuracy = (float)correct_chars/((float) (correct_chars + wrong_chars));
        sprintf(accuracy_str, "%.1f%%", accuracy * 100); 


        /****************************************************/
        /*  ---------- If user typed correct character, handle it: --------------- */
        if (TuxInput_MatchTarget(phrases[cur_phrase], (size_t)cursor, tmp,
                                 settings.braille != 0, &match_advance))
        {
          cursor += (int)match_advance;
          correct_chars++;
          ascii_mismatch_streak = 0;
          sync_braille_letter_pos(phrases[cur_phrase], cursor);
          
          /* --------- Announcing the next word to Type --------------------------*/
          if (phrases[cur_phrase][cursor - 1] == L' ')
          {
            say_practice_word_cue(cur_phrase, cursor, (pphrase == NULL) ? 1 : 0);
          }
          else
          {
            wchar_t *rem_letters = get_next_word_letters(cur_phrase, cursor, 1);
            PlaySound(snd_ok);
            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%S",
                        rem_letters ? rem_letters : L"");
            free(rem_letters);
          }

          /* Handle wrapping if we are at the end of the current display. */
          /* NOTE now also checking for space at end of line so we wrap   */
          /* automatically without waiting for user to type invisible     */
          /* space                                                        */
          if (cursor >= prev_wrap + wrap_pt + 2) /* wrap onto next line */
          {
            /* This will cause the next line of the phrase to be drawn: */
            prev_wrap = prev_wrap + wrap_pt + 2;
            state = 1;
          }
          else if ((cursor == prev_wrap + wrap_pt + 1) /* skip terminal space */
               && (phrases[cur_phrase][cursor] == ' '))
          {
            /* Need to increment cursor another time in this case: */
            cursor ++;
            prev_wrap = prev_wrap + wrap_pt + 2;
            state = 1;
          }
          else
            state = 2;

          /* Redraw everything below any "completed" lines of input text, */
          /* except we don't want to redraw keyboard to avoid flicker:    */
          draw_user_feedback_line(&phrases[cur_phrase][prev_wrap], cursor - prev_wrap,
                                  NULL, NULL);
          update_stats_surfaces(time_str, chars_typed_str, cpm_str, wpm_str,
                                errors_str, accuracy_str);
          T4K_PresentScreen();

          /* If player has completed phrase, celebrate! */
          if (cursor == wcslen(phrases[cur_phrase]))
          {
			/* Annoncing the result */ 
			T4K_Tts_say(DEFAULT_VALUE,DEFAULT_VALUE,INTERRUPT,
			      gettext("Wow. you completed sentence with %s characters in \
			      %s time, your speed is %s word per minut and \
			      percentage of accuracy is %s"),chars_typed_str,time_str,
			      wpm_str,accuracy_str);
            /* Draw Tux celebrating: */
            {
              int done = 0;

              PlaySound(cheer);

              while (!done)
              {
                while (SDL_PollEvent(&event))
                {
                  if ((event.type == SDL_EVENT_KEY_DOWN)
                    ||(event.type == SDL_EVENT_MOUSE_BUTTON_DOWN))
                    done = 1;
                }

                /* Draw Tux: */
                SDL_BlitSurface(CurrentBkgd(), &tux_loc, screen, &tux_loc);
                if (tux_win && tux_win->frame[tux_win->cur])
                  SDL_BlitSurface(tux_win->frame[tux_win->cur], NULL, screen, &tux_loc);
                T4K_PresentScreen();
                NEXT_FRAME(tux_win);
                SDL_Delay(200);
              }
              SDL_FlushEvent(SDL_EVENT_TEXT_INPUT);
              SDL_FlushEvent(SDL_EVENT_TEXT_EDITING);
            }

            /* if we are just doing a single phrase passed as arg to function, */
            /* we stop here:                                                   */
            if (once_only)
              quit = 2; /* completed phrase normally */
            else  /* means we are using the phrases from the file */
            {
              /* Go on to next phrase, or back to first one if all done */
              if (cur_phrase + 1 < num_phrases)
                cur_phrase++;
              else
                cur_phrase = 0;
            }
            state = 0;
          }
        }
        /* -------- handle incorrect key press: -------------*/
        else
        {
          if ( key != -1 ) 
          {
            keypress1= GetWrongKeypress(key);
          
            if (keypress1) // avoid segfault if NULL
            {
              SDL_BlitSurface(keypress1, NULL, screen, &keyboard_loc);
              SDL_FreeSurface(keypress1);
            }
          }
          state = 2;

          /* Also, don't count spacebar as wrong on first char */
          /* after wrap because we automatically skip it above */
          if ((cursor != prev_wrap) || (tmp != L' '))
          {
            wrong_chars++;
            sprintf(errors_str, "%d", wrong_chars);
            accuracy = (correct_chars + wrong_chars == 0)
                         ? 1.0f
                         : (float)correct_chars / ((float)(correct_chars + wrong_chars));
            sprintf(accuracy_str, "%.1f%%", accuracy * 100);
            update_stats_surfaces(time_str, chars_typed_str, cpm_str, wpm_str,
                                  errors_str, accuracy_str);
            PlaySound(wrong);

            /* Announce the letter again when incorrect letter. */
            if (!settings.braille)
            {
              if (!settings.use_english &&
                  phrases[cur_phrase][cursor] >= 0x0800 &&
                  ((tmp >= L'a' && tmp <= L'z') || (tmp >= L'A' && tmp <= L'Z')))
              {
                ascii_mismatch_streak++;
              }
              else
              {
                if (ascii_mismatch_streak >= 3)
                {
                  draw_user_feedback_line(&phrases[cur_phrase][prev_wrap], cursor - prev_wrap,
                                          NULL, NULL);
                  T4K_PresentScreen();
                }
                ascii_mismatch_streak = 0;
              }

              if (ascii_mismatch_streak >= 3)
              {
                char hint_msg[160];
                snprintf(hint_msg, sizeof(hint_msg), "Switch keyboard layout to %s InScript",
                         settings.theme_name[0] ? settings.theme_name : "selected language");
                draw_user_feedback_line(&phrases[cur_phrase][prev_wrap], cursor - prev_wrap,
                                        hint_msg, &yellow);
                T4K_PresentScreen();
              }

              if (ascii_mismatch_streak >= 3 && !layout_hint_spoken)
              {
                wchar_t *next_letters = get_next_word_letters(cur_phrase, cursor, 1);
                layout_hint_spoken = 1;
                T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT,
                            "Please switch keyboard layout to %s. Type %S",
                            settings.theme_name[0] ? settings.theme_name : "selected language",
                            next_letters ? next_letters : L"");
                free(next_letters);
              }
              else
              {
                wchar_t *next_letters = get_next_word_letters(cur_phrase, cursor, 1);
                T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "Type %S",
                            next_letters ? next_letters : L"");
                free(next_letters);
              }
            }
            else
            {
              wchar_t target_ch = get_effective_target_char(phrases[cur_phrase], (size_t)cursor);
              int entry_idx = braille_find_entry(target_ch, settings.use_english, NULL);
              if (entry_idx >= 0)
              {
                size_t j;
                size_t len = 0;
                wchar_t tts_temp_buf[256];
                wchar_t *next_ltr = get_next_word_letters(cur_phrase, cursor, 0);
                tts_temp_buf[0] = L'\0';
                for (j = 0; braille_key_value_map[entry_idx].key[j] != L'\0' && len + 4 < 256; j++)
                {
                  wchar_t dk = braille_key_value_map[entry_idx].key[j];
                  wchar_t num_ch = L'\0';
                  if (dk == L'f') num_ch = L'1';
                  else if (dk == L'd') num_ch = L'2';
                  else if (dk == L's') num_ch = L'3';
                  else if (dk == L'j') num_ch = L'4';
                  else if (dk == L'k') num_ch = L'5';
                  else if (dk == L'l') num_ch = L'6';
                  if (num_ch != L'\0')
                  {
                    tts_temp_buf[len++] = num_ch;
                    tts_temp_buf[len++] = L' ';
                    tts_temp_buf[len++] = L',';
                  }
                }
                tts_temp_buf[len] = L'\0';
                T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "Type %S with dot %S",
                            next_ltr ? next_ltr : L"", tts_temp_buf);
                free(next_ltr);
              }
            }
          }
        }
        }
	}

    }  /* ----- End of SDL_PollEvent() loop -------------- */

    /* Draw next tux frame if appropriate: */
    if ((SDL_GetTicks() - tuxtime) > SPRITE_FRAME_TIME)
    {
      tuxtime = SDL_GetTicks();

      SDL_BlitSurface(CurrentBkgd(), &tux_loc, screen, &tux_loc);

      if (tux_stand && tux_stand->frame[tux_stand->cur])
        SDL_BlitSurface(tux_stand->frame[tux_stand->cur], NULL, screen, &tux_loc);
      NEXT_FRAME(tux_stand);
      screen_dirty = 1;
    }

    if (screen_dirty)
      T4K_PresentScreen();

    {
      Uint64 elapsed = SDL_GetTicks() - frame_start;
      if (elapsed < 33)
        SDL_Delay((Uint32)(33 - elapsed));
    }

  }while (!quit);  /* ------- End of main event loop ------------- */

  TuxInput_EndSession();

  savekeyboard();

  practice_unload_media();

  return (quit == 1) ? 1 : 0;
}



/************************************************************************/
/*                                                                      */ 
/*       "Private" functions (local to practice.c)                      */
/*                                                                      */
/************************************************************************/

/* Select appropriate font sizes based on the screen we're working with: */
static void calc_font_sizes(void)
{
  fontsize = (screen->h)/28;
  medfontsize = fontsize * 1.5;
  bigfontsize = fontsize * 4;
}

static int practice_load_media(void)
{
  int i;	
  char fn[FNLEN];
  int load_failed = 0;
  int labels_ok = 0;

  DEBUGCODE { printf("Entering practice_load_media\n"); }


  /* load needed SDL_Surfaces: */
  LoadBothBkgds("main_bkg.png");
  hands = LoadImage("hands/hands.png", IMG_ALPHA);
  hand_shift[0] = LoadImage("hands/none.png", IMG_ALPHA);
  hand_shift[1] = LoadImage("hands/lshift.png", IMG_ALPHA);
  hand_shift[2] = LoadImage("hands/rshift.png", IMG_ALPHA);
  keyboard = LoadImage("keyboard/keyboard.png", IMG_ALPHA);

  for (i = 0; i < 10; i++)
  {
    sprintf(fn, "hands/%d.png", i);
    hand[i] = LoadImage(fn, IMG_ALPHA);
    if (!hand[i])
      load_failed = 1;
  }

  for (i = 1; i < 65; i++)
  {
    sprintf(fn, "braille_hands/%d.png", i);
    braille_hand[i] = LoadImage(fn, IMG_ALPHA);
    if (!braille_hand[i])
      load_failed = 1;
  }

  /* load tux sprites: */
  tux_win = LoadSprite("tux/win", IMG_ALPHA);
  tux_stand = LoadSprite("tux/stand", IMG_ALPHA);
  /* load needed sounds: */
  wrong = LoadSound("buzz.wav");
  cheer = LoadSound("cheer.wav");
  snd_ok = LoadSound("tock.wav");

  /* load needed fonts: */
  calc_font_sizes();

  /* create labels: */
  labels_ok = create_labels();

  /* Get out if anything failed to load (except sounds): */
  if (load_failed
    ||!hands
    ||!CurrentBkgd()
    ||!tux_win
    ||!tux_stand
    ||!keyboard
    ||!hand_shift[0]
    ||!hand_shift[1]
    ||!hand_shift[2]
    ||!labels_ok)
  {
    fprintf(stderr, "practice_load_media() - failed to load needed media \n");
    print_load_results();
    return 0;
  }

  /* Now render letters for glyphs in alphabet: */
  /* This is used for keyboard graphic */
  RenderLetters(fontsize);
  GenerateKeyboard(keyboard);

  LOG("DONE - Loading practice media\n");
  DEBUGCODE { printf("Leaving practice_load_media\n"); }
  return 1;
}



static void print_load_results(void)
{
  LOG("\npractice - print_load_results:\n");
 /* Get out if anything failed to load: */
  if (!CurrentBkgd())
    { LOG("CurrentBkgd() did not load\n");}
  if (!hands)
    { LOG("hands did not load\n");}
  if (!tux_win)
    { LOG("tux_win did not load\n");}
  if (!tux_stand)
    { LOG("tux_stand did not load\n");}
  if (!keyboard)
    { LOG("keyboard did not load\n");}
  if (!hand_shift[0])
    { LOG("hand_shift[0] did not load\n");}
  if (!hand_shift[1])
    { LOG("hand_shift[1] did not load\n");}
  if (!hand_shift[2])
    { LOG("hand_shift[2] did not load\n");}
  if (!time_label_srfc)
    { LOG("time_label_srfc did not load\n");}
  if (!chars_label_srfc)
    { LOG("chars_label_srfc did not load\n");}
  if (!cpm_label_srfc)
    { LOG("cpm_label_srfc did not load\n");}
  if (!wpm_label_srfc)
    { LOG("wpm_label_srfc did not load\n");}
  if (!time_label_srfc)
    { LOG("time_label_srfc did not load\n");}
  if (!errors_label_srfc)
    { LOG("errors_label_srfc did not load\n");}
  if (!accuracy_label_srfc)
    { LOG("accuracy_label_srfc did not load\n");}

  LOG("End print_load_results()\n\n");
}

static void recalc_positions(void)
{
  int text_height;
  calc_font_sizes();
  text_height = fontsize * 1.5;

  DEBUGCODE
  {
    fprintf(stderr, "Entering recalc_positions(), screen is %d x %d\n", screen->w, screen->h); 
  }

  if (!keyboard
    ||!tux_win
    ||!tux_win->frame[0]
    ||!hand[0])
  {
    fprintf(stderr, "recalc_positions() - needed ptr invalid - returning\n");
  } 

  /* Screen is divided into three areas or 'panes' : */
  /*
        *************************************
        *        *                          *
        * left   *           top            *
        *        *                          *
        *        ****************************
        *        *                          *
        *        *                          *
        *        *          bottom          *
        *        *                          *
        *        *                          *
        *************************************
  */

  left_pane.x = 0;
  left_pane.y = 0;
  left_pane.w = screen->w * 0.25;
  left_pane.h = screen->h;

  top_pane.x = screen->w * 0.25;
  top_pane.y = 0;
  top_pane.w = screen->w * 0.75;
  top_pane.h = screen->h * 0.4;

  bottom_pane.x = screen->w * 0.25;
  bottom_pane.y = screen->h * 0.4;
  bottom_pane.w = screen->w * 0.75;
  bottom_pane.h = screen->h * 0.6;

  /* Set up all the locations within the left pane: */
  tux_loc.x = left_pane.x + 5;
  tux_loc.y = left_pane.y + 5;
  tux_loc.w = tux_stand->frame[0]->w;
  tux_loc.h = tux_stand->frame[0]->h;

  time_label.x = left_pane.x + 5;
  time_label.y = tux_loc.y + tux_loc.h;
  time_label.w = left_pane.w - 5;
  time_label.h = text_height;

  time_rect.x = left_pane.x + 5;
  time_rect.y = time_label.y + time_label.h;
  time_rect.w = left_pane.w - 5;
  time_rect.h = text_height;

  chars_typed_label.x = left_pane.x + 5;
  chars_typed_label.y = time_rect.y + time_rect.h;
  chars_typed_label.w = left_pane.w - 5;
  chars_typed_label.h = text_height;

  chars_typed_rect.x = left_pane.x + 5;
  chars_typed_rect.y = chars_typed_label.y + chars_typed_label.h;
  chars_typed_rect.w = left_pane.w - 5;
  chars_typed_rect.h = text_height;

  cpm_label.x = left_pane.x + 5;
  cpm_label.y = chars_typed_rect.y + chars_typed_rect.h;
  cpm_label.w = left_pane.w - 5;
  cpm_label.h = text_height;

  cpm_rect.x = left_pane.x + 5;
  cpm_rect.y = cpm_label.y + cpm_label.h;
  cpm_rect.w = left_pane.w - 5;
  cpm_rect.h = text_height;

  wpm_label.x = left_pane.x + 5;
  wpm_label.y = cpm_rect.y + cpm_rect.h;
  wpm_label.w = left_pane.w - 5;
  wpm_label.h = text_height;

  wpm_rect.x = left_pane.x + 5;
  wpm_rect.y = wpm_label.y + wpm_label.h;
  wpm_rect.w = left_pane.w - 5;
  wpm_rect.h = text_height;

  errors_label.x = left_pane.x + 5;
  errors_label.y = wpm_rect.y + wpm_rect.h;
  errors_label.w = left_pane.w - 5;
  errors_label.h = text_height;

  errors_rect.x = left_pane.x + 5;
  errors_rect.y = errors_label.y + errors_label.h;
  errors_rect.w = left_pane.w - 5;
  errors_rect.h = text_height;

  accuracy_label.x = left_pane.x + 5;
  accuracy_label.y = errors_rect.y + errors_rect.h;
  accuracy_label.w = left_pane.w - 5;
  accuracy_label.h = text_height;

  accuracy_rect.x = left_pane.x + 5;
  accuracy_rect.y = accuracy_label.y + accuracy_label.h;
  accuracy_rect.w = left_pane.w - 5;
  accuracy_rect.h = text_height;

  /* Set up all the locations within the top pane: */
  phr_text_rect.x = top_pane.x + 5;
  phr_text_rect.y = top_pane.y + top_pane.h * 0.3;
  phr_text_rect.w = top_pane.w - 5;
  phr_text_rect.h = medfontsize;

  /* we can't just use phr_text_rect.w to calc wrap */
  /* because SDL_BlitSurface() clobbers it: */
  phrase_draw_width = phr_text_rect.w;

  user_text_rect.x = top_pane.x + 5;
  user_text_rect.y = top_pane.y + top_pane.h * 0.6;
  user_text_rect.w = top_pane.w - 5;
  user_text_rect.h = medfontsize * 1.5;

  /* Set up all the locations within the bottom pane: */
  keyboard_loc.x = bottom_pane.x + bottom_pane.w/4 - keyboard->w/4;
  keyboard_loc.y = bottom_pane.y + 5;
  keyboard_loc.w = keyboard->w;
  keyboard_loc.h = keyboard->h;

  hand_loc.x = keyboard_loc.x;
  hand_loc.y = keyboard_loc.y + keyboard_loc.h + 20;
  hand_loc.w = (hand[0]->w);
  hand_loc.h = (hand[0]->h);


  nextletter_rect.x = keyboard_loc.x + keyboard_loc.w - 80;
  nextletter_rect.y = keyboard_loc.y + keyboard_loc.h;
  nextletter_rect.w = bigfontsize * 1.5;
  nextletter_rect.h = bigfontsize * 1.5;

}


static void practice_unload_media(void)
{
  int i;

  FreeBothBkgds();
  FreeLetters(); 

  if (time_label_srfc)
    SDL_FreeSurface(time_label_srfc);
  time_label_srfc = NULL;

  if (chars_label_srfc)
    SDL_FreeSurface(chars_label_srfc);
  chars_label_srfc = NULL;

  if (cpm_label_srfc)
    SDL_FreeSurface(cpm_label_srfc);
  cpm_label_srfc = NULL;

  if (wpm_label_srfc)
    SDL_FreeSurface(wpm_label_srfc);
  wpm_label_srfc = NULL;

  if (errors_label_srfc)
    SDL_FreeSurface(errors_label_srfc);
  errors_label_srfc = NULL;

  if (accuracy_label_srfc)
    SDL_FreeSurface(accuracy_label_srfc);
  accuracy_label_srfc = NULL;

  if (hands)
    SDL_FreeSurface(hands);
  hands = NULL;

  for(i = 0; i < 3; i++)
  {
    if (hand_shift[i])
      SDL_FreeSurface(hand_shift[i]);
    hand_shift[i] = NULL;
  }

  if (keyboard)
    SDL_FreeSurface(keyboard);
  keyboard = NULL;

  for (i = 0; i < 10; i++) 
  {
    if (hand[i])
      SDL_FreeSurface(hand[i]);
    hand[i] = NULL;
  }

  if (tux_stand)
  {
    FreeSprite(tux_stand);
    tux_stand = NULL;
  }

  if (tux_win)
  {
    FreeSprite(tux_win);
    tux_win = NULL;
  }

  if (cheer)
    Mix_FreeChunk(cheer);
  cheer = NULL;

  if (wrong)
    Mix_FreeChunk(wrong);
  wrong = NULL;
}


// /* looks like dead code: */
// static void show(char t)
// {
//   SDL_Rect dst;
//   SDL_Surface* s = NULL;
// 
//   s = GetWhiteGlyph((int)t);
//   if (!s)
//     return; 
// 
//   dst.x = 320 - (s->w/2);
//   dst.y = 100;
//   dst.w = s->w;
//   dst.h = s->h;
//   SDL_BlitSurface(s, NULL, screen, &dst);
// }


/* Looks for phrases.txt in theme, then in default if not found, */
/* loads it into phrases[][] array.  Returns number of phrases   */
/* successfully loaded.                                          */
static int load_phrases(const char* phrase_file)
{
  int found = 0;
  int num_phrases = 0;
  char buf[MAX_PHRASE_LENGTH];
  FILE* fp;
  char fn[FNLEN];

  /* If using theme, look there first: */
  if (!settings.use_english)
  {
    sprintf(fn , "%s/%s", settings.theme_data_path, phrase_file);
    if (CheckFile(fn))
      found = 1;
  }

  /* Now checking English: */
  if (!found)
  {
    sprintf(fn , "%s/%s", settings.default_data_path, phrase_file);
    if (CheckFile(fn))
      found = 1;
  }

  if (!found)
  {
    fprintf(stderr, "Could not find phrases file '%s' - cannot do Practice\n",
                   phrase_file);
    return 0;
  }

  DEBUGCODE { printf("load_phrases(): phrases file is '%s'\n", fn ); }

  /* We know it will open OK because we already ran CheckFile() on it */ 
  fp = fopen(fn, "r");

  /* So now copy each line into phrases array: */
  /* NOTE we need to convert to wchar_t so just fscanf won't work! */
  while (num_phrases < MAX_PHRASES && fgets(buf, sizeof(buf), fp) != NULL)
  {
    TuxInput_StripTrailingCRLF(buf);
    if (buf[0] == '\0')
      continue;
    ConvertFromUTF8(phrases[num_phrases], buf, MAX_PHRASE_LENGTH);
    TuxInput_StripTrailingCRLF_w(phrases[num_phrases]);
    TuxInput_NormalizeTarget_w(phrases[num_phrases]);
    if (phrases[num_phrases][0] == L'\0')
      continue;
    DEBUGCODE {printf("phrase %d:\t%S\n", num_phrases, phrases[num_phrases]);}
    num_phrases++;
  }

  fclose(fp);

  DOUT(num_phrases);

  return num_phrases;
}



/* Returns index relative to wstr of last char to be printed before break.  */
/* (i.e. end of last full word that fits within 'width'                     */
static int find_next_wrap(const wchar_t* wstr, int font_size, int width)
{
  wchar_t buf[MAX_PHRASE_LENGTH];
  char UTF8buf[MAX_PHRASE_LENGTH];
  SDL_Surface* s = NULL;
  int word_end = -1;
  int prev_word_end = -1;

  int i = 0;
  int phr_length = 0;
  int test_w = 0;      /* The width in pixels of the SDL-rendered string */
  /* FIXME get rid of this once overhaul done: */

  LOG("Entering find__next_wrap\n");

  /* Make sure args OK: */
  if (!wstr)
  {
    fprintf(stderr, "find_next_wrap() - error - invalid string argument\n");
    return -1;
  }

  DOUT(width);
  DEBUGCODE{ fprintf(stderr, "wstr = %S\n", wstr);}
  
  phr_length = wcslen(wstr);

  DOUT(phr_length);
  /* Using 'MAX_PHRASE_LENGTH - 1' will make sure our copied string is   */
  /* null-terminated, even if it didn't fit.                             */

  if (phr_length > (MAX_PHRASE_LENGTH - 1))
  {
    fprintf(stderr, "find_next_wrap() - error - phrase exceeds MAX_PHRASE_LENGTH\n");
    return -1;
  }

  /* The function will eventually return from within the loop */
  while(1)
  {
    /* Find next either next space or end of string to check width */
    for( ; 
        i < phr_length  &&  wstr[i] != ' ';
        i++);

    DOUT(i);

    /* If exited because space found, back up one so we are at last char in word: */
    if (wstr[i] == ' ')
      word_end = i - 1;
    else
      word_end = i;

    /* See if we have exceeded the width */
    /* Copy string into buf and null terminate after point to be checked: */
    wcsncpy(buf, wstr, MAX_PHRASE_LENGTH);
    buf[word_end + 1] = '\0';
    DEBUGCODE{ fprintf(stderr, "buf = %S\n", buf);}

    /* Need to convert to UTF8 because couldn't get UNICODE version to work: */
    ConvertToUTF8(buf, UTF8buf, MAX_PHRASE_LENGTH);
    /*  Now check width of string: */
    s = SimpleText(UTF8buf, font_size, &white);
    if (!s)
    {
      /* An error occurred: */
      return -1;
    }

    test_w = s->w;
    SDL_FreeSurface(s);
    s = NULL;

    DOUT(test_w);
    DOUT(width);
    /* If we've gone past the width, the previous space was the wrap point, */
    /* whether or not we are at the end of the string:                      */
    if (test_w > width)
    {
      DEBUGCODE
      {
        fprintf(stderr, "width exceeded, returning end of previous word as wrap point\n");
        fprintf(stderr, "prev_word_end is %d\n", prev_word_end); 
        fprintf(stderr, "leaving find_next_wrap()\n");
      }
      return prev_word_end; 
    }
    else
    {
      if (i >= phr_length)
      {
        DEBUGCODE
        {
          fprintf(stderr, "width not exceeded, returning because end of string reached\n");
          fprintf(stderr, "word_end is %d\n", word_end); 
        }
        /* We reached the end of the phrase without exceeding the width, */
        /* so just return our current position: */ 
        return word_end;
      }
      else
      {
        prev_word_end = word_end;
        i++;
      }
    }
  }
}


static wchar_t get_effective_target_char(const wchar_t *str, size_t index)
{
  if (!str)
    return L'\0';
  if (!settings.braille)
  {
    wchar_t chillu = TuxInput_ZwjChilluToAtomic(str[index]);
    if (chillu != 0 && str[index + 1] == 0x0D4D && str[index + 2] == 0x200D)
      return chillu;
  }
  return str[index];
}

/* FIXME this isn't very safe because index could be out of allocated string, */
/* and there a very good way to test for this within this function.           */
/* Displays the next letter to be typed in a large font */
static void display_next_letter(const wchar_t *str, Uint16 index)
{
  wchar_t ltr[2];
  SDL_Surface* s = NULL;

  if (!str || (index >= MAX_PHRASE_LENGTH))
    return;

  ltr[0] = get_effective_target_char(str, index);
  ltr[1] = '\0';

  s = BlackOutline_w(ltr, bigfontsize, &white, 1);

  if (s)
  {
    SDL_BlitSurface(CurrentBkgd(), &nextletter_rect, screen, &nextletter_rect);
    SDL_BlitSurface(s, NULL, screen, &nextletter_rect);
    SDL_FreeSurface(s);
    s = NULL;
  }
}


SDL_Surface* GetKeypress1(int index)
{
	char buf[50];
	GetKeyPos(index,buf);
	return (LoadImage(buf, IMG_ALPHA));
}


SDL_Surface* GetWrongKeypress(int index)
{
	char buf[50];
	GetWrongKeyPos(index,buf);
	return (LoadImage(buf, IMG_ALPHA));
}


SDL_Surface* GetKeypress2(int index)
{
 
	char buf[50];
	GetKeyShift(index, buf);
	return (LoadImage(buf, IMG_ALPHA));
}

static int create_labels(void)
{
  if (time_label_srfc)
    SDL_FreeSurface(time_label_srfc); 
  time_label_srfc = BlackOutline(_("Time"), fontsize, &yellow);

  if (chars_label_srfc)
    SDL_FreeSurface(chars_label_srfc); 
  chars_label_srfc = BlackOutline(_("Chars"), fontsize, &yellow);

  if (cpm_label_srfc)
    SDL_FreeSurface(cpm_label_srfc);
  cpm_label_srfc = BlackOutline(_("CPM"), fontsize, &yellow);

  if (wpm_label_srfc)
    SDL_FreeSurface(wpm_label_srfc); 
  wpm_label_srfc = BlackOutline(_("WPM"), fontsize, &yellow);

  if (errors_label_srfc)
    SDL_FreeSurface(errors_label_srfc); 
  errors_label_srfc = BlackOutline(_("Errors"), fontsize, &yellow);

  if (accuracy_label_srfc)
    SDL_FreeSurface(accuracy_label_srfc); 
  accuracy_label_srfc = BlackOutline(_("Accuracy"), fontsize, &yellow);

  if (time_label_srfc
   && chars_label_srfc
   && cpm_label_srfc
   && wpm_label_srfc
   && errors_label_srfc
   && accuracy_label_srfc)
    return 1;
  else
    return 0;
}

static void update_stats_surfaces(const char* time_str, const char* chars_typed_str,
                                  const char* cpm_str, const char* wpm_str,
                                  const char* errors_str, const char* accuracy_str)
{
  struct {
    const char* text;
    SDL_Rect* rect;
  } fields[6] = {
    {time_str, &time_rect},
    {chars_typed_str, &chars_typed_rect},
    {cpm_str, &cpm_rect},
    {wpm_str, &wpm_rect},
    {errors_str, &errors_rect},
    {accuracy_str, &accuracy_rect}
  };

  for (int i = 0; i < 6; i++)
  {
    SDL_BlitSurface(CurrentBkgd(), fields[i].rect, screen, fields[i].rect);
    if (fields[i].text && fields[i].text[0] != '\0')
    {
      SDL_Surface* s = BlackOutline(fields[i].text, fontsize, &white);
      if (s)
      {
        SDL_BlitSurface(s, NULL, screen, fields[i].rect);
        SDL_FreeSurface(s);
      }
    }
  }
}

static void draw_user_feedback_line(const wchar_t* confirmed_line, int confirmed_len,
                                    const char* ime_suffix_utf8, const SDL_Color* suffix_col)
{
  SDL_BlitSurface(CurrentBkgd(), &user_text_rect, screen, &user_text_rect);
  int x_off = 0;

  if (confirmed_line && confirmed_len > 0)
  {
    SDL_Surface* base = BlackOutline_w(confirmed_line, medfontsize, &white, confirmed_len);
    if (base)
    {
      SDL_BlitSurface(base, NULL, screen, &user_text_rect);
      x_off = base->w + 8;
      SDL_FreeSurface(base);
    }
  }

  if (ime_suffix_utf8 && ime_suffix_utf8[0] != '\0')
  {
    const SDL_Color* col = suffix_col ? suffix_col : &yellow;
    SDL_Surface* hint = BlackOutline(ime_suffix_utf8, fontsize, col);
    if (hint)
    {
      SDL_Rect dst = user_text_rect;
      dst.x += x_off;
      if (dst.x < user_text_rect.x + user_text_rect.w - 20)
        SDL_BlitSurface(hint, NULL, screen, &dst);
      SDL_FreeSurface(hint);
    }
  }
}


/*****************************************************************
 * Set the finger to the curresponding letter, if braille mode 
 * is enabled fingers will be shown  
 * **************************************************************/
void set_hand(int cursor,int cur_phrase)
{
	int fing,j,i;	
	if (!settings.braille)
    {
			
			int key = GetIndex(get_effective_target_char(phrases[cur_phrase], (size_t)cursor));
			int fing = GetFinger(key);
			int shift = GetShift(key);
			keypress1 = GetKeypress1(key);
			keypress2 = GetKeypress2(key);
 
			SDL_BlitSurface(CurrentBkgd(), &hand_loc, screen, &hand_loc);
			SDL_BlitSurface(hands, NULL, screen, &hand_loc);

			if (fing >= 0) 
				SDL_BlitSurface(hand[fing], NULL, screen, &hand_loc);

			SDL_BlitSurface(hand_shift[shift], NULL, screen, &hand_loc);

			if (keypress1)
			{
				SDL_BlitSurface(keypress1, NULL, screen, &keyboard_loc);
				SDL_FreeSurface(keypress1);
				keypress1 = NULL;
			}

			if (keypress2)
			{
				SDL_BlitSurface(keypress2, NULL, screen, &keyboard_loc);
				SDL_FreeSurface(keypress2);
				keypress2 = NULL;
			}
	    }
	    else
		{
			wchar_t target_ch = get_effective_target_char(phrases[cur_phrase], (size_t)cursor);
			if (target_ch == L' ')
			{
				fing = 64;
				SDL_BlitSurface(CurrentBkgd(), &hand_loc, screen, &hand_loc);
				SDL_BlitSurface(hands, NULL, screen, &hand_loc);
				if (braille_hand[fing])
					SDL_BlitSurface(braille_hand[fing], NULL, screen, &hand_loc);
			}
			else
			{
				int entry_idx = braille_find_entry(target_ch, settings.use_english, &braille_letter_pos);
				if (entry_idx >= 0)
				{
					fing = 0;
					for (j = 0; braille_key_value_map[entry_idx].key[j] != L'\0'; j++)
					{
						wchar_t dk = braille_key_value_map[entry_idx].key[j];
						if (dk == L'f') fing += 1;
						else if (dk == L'd') fing += 2;
						else if (dk == L's') fing += 4;
						else if (dk == L'j') fing += 8;
						else if (dk == L'k') fing += 16;
						else if (dk == L'l') fing += 32;
					}
					if (fing >= 0 && fing < 65)
					{
						SDL_BlitSurface(CurrentBkgd(), &hand_loc, screen, &hand_loc);
						SDL_BlitSurface(hands, NULL, screen, &hand_loc);
						if (braille_hand[fing])
							SDL_BlitSurface(braille_hand[fing], NULL, screen, &hand_loc);
					}
				}
			}
		}
}

/****************************************************************************
 * get the remaining letter 
 * if till_next_space  is 1 then get lettesrs till a space reached
 * otherwise return only next charecter
 * *************************************************************************/
static void sync_braille_letter_pos(const wchar_t *phrase, int idx)
{
	wchar_t ch;
	if (!settings.braille || !phrase || idx < 0)
		return;
	ch = get_effective_target_char(phrase, (size_t)idx);
	braille_letter_pos = 0;
	if (ch != L'\0' && ch != L' ')
		braille_find_entry(ch, settings.use_english, &braille_letter_pos);
}

static void say_practice_word_cue(int cur_phrase_idx, int cur_pos, int include_word)
{
	wchar_t *letters = get_next_word_letters(cur_phrase_idx, cur_pos, 1);
	if (include_word)
	{
		wchar_t *word = get_next_word(cur_phrase_idx, cur_pos);
		T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%S. %S",
		            word ? word : L"", letters ? letters : L"");
		free(word);
	}
	else
	{
		T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%S",
		            letters ? letters : L"");
	}
	free(letters);
}

static void append_cue_wstr(wchar_t *dst, size_t cap, size_t *pos, const wchar_t *src)
{
	size_t slen;
	if (!dst || !pos || !src || *pos >= cap)
		return;
	slen = wcslen(src);
	if (*pos + slen >= cap)
		slen = cap - 1 - *pos;
	if (slen > 0)
	{
		wmemcpy(dst + *pos, src, slen);
		*pos += slen;
	}
	dst[*pos] = L'\0';
}

wchar_t *get_next_word_letters(int cur_phrase,int cursor,int till_next_space)
{
	size_t iter, i, len;
	const size_t cap = 1000;
	wchar_t *temp = (wchar_t *)calloc(cap, sizeof(wchar_t));
	if (!temp)
		return NULL;

	len = wcslen(phrases[cur_phrase]);
	iter = 0;
	for (i = (cursor > 0) ? (size_t)cursor : 0; i < len && iter + 16 < cap; i++)
	{
		wchar_t ch = phrases[cur_phrase][i];
		if (ch == L' ')
			break;

		if (ch == L',')
			append_cue_wstr(temp, cap, &iter, L"comma");
		else if (ch == L'.')
			append_cue_wstr(temp, cap, &iter, L"full stop");
		else if (ch == L'\'')
			append_cue_wstr(temp, cap, &iter, L"apostrophe");
		else if (ch == L';')
			append_cue_wstr(temp, cap, &iter, L"semicolon");
		else if (ch == L':')
			append_cue_wstr(temp, cap, &iter, L"colon");
		else if (ch == L'?')
			append_cue_wstr(temp, cap, &iter, L"Question mark");
		else if (ch == L'-')
			append_cue_wstr(temp, cap, &iter, L"Hyphen");
		else
		{
			if (iswupper((wint_t)ch))
				append_cue_wstr(temp, cap, &iter, L"Capital ");

			if (towlower((wint_t)ch) == L'a')
			{
				append_cue_wstr(temp, cap, &iter, L"[[eI]] ");
			}
			else if (iter + 2 < cap)
			{
				temp[iter++] = ch;
				temp[iter++] = L' ';
				temp[iter] = L'\0';
			}
		}

		if (till_next_space == 0)
			break;
	}

	if (i < len && phrases[cur_phrase][i] == L' ')
		append_cue_wstr(temp, cap, &iter, L"space.");

	return temp;
}

/*********************************************************
 * Get the next word 
 ********************************************************/
wchar_t *get_next_word(int cur_phrase,int cursor)
{
	size_t iter, i, len;
	const size_t cap = 1000;
	wchar_t *temp = (wchar_t *)calloc(cap, sizeof(wchar_t));
	if (!temp)
		return NULL;

	len = wcslen(phrases[cur_phrase]);
	for (iter = 0, i = (cursor > 0) ? (size_t)cursor : 0; i < len && iter + 1 < cap; i++)
	{
		if (phrases[cur_phrase][i] == L' ')
			break;
		temp[iter++] = phrases[cur_phrase][i];
	}
	temp[iter] = L'\0';
	return temp;
}
