/*
   editor.c:

   Description: word- and phrase list-editing functionality for
   Tux Typing.
   
   Copyright 2009, 2010.
   Authors: Sarah Frisk <ssfrisk@gmail.com> and 
            David Bruce <davidstuartbruce@gmail.com>.
   Project email: <tux4kids-tuxtype-dev@lists.alioth.debian.org>
   Project website: http://tux4kids.alioth.debian.org

   editor.c is part of Tux Typing, a.k.a "tuxtype".

Tux Typing is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 3 of the License, or
(at your option) any later version.

Tux Typing is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/



#include "globals.h"
#include "funcs.h"
#include "SDL_extras.h"
#include <SDL3_image/SDL_image.h>
#include "convert_utf.h"
#include <ctype.h>
#include "editor.h"
#include "typing_input.h"

static void get_editor_words_dir(char *wordsDir, size_t size)
{
  if (!settings.use_english && settings.theme_data_path[0] != '\0')
  {
    snprintf(wordsDir, size, "%s/words", settings.theme_data_path);
    if (CheckFile(wordsDir))
    {
      DEBUGCODE { fprintf(stderr, "Theme wordlist path found: %s\n", wordsDir); }
      return;
    }
  }

  snprintf(wordsDir, size, "%s/words", settings.user_settings_path);
  if (CheckFile(wordsDir))
  {
    DEBUGCODE { fprintf(stderr, "User specific wordlist path found: %s\n", wordsDir); }
    return;
  }

  DEBUGCODE { fprintf(stderr, "Editor: checking directory: %s/words\n", settings.var_data_path); }
  snprintf(wordsDir, size, "%s/words", settings.var_data_path);
}


void ChooseListToEdit(void)
{
  SDL_Surface* new_button = NULL;
  SDL_Surface* remove_button = NULL;
  SDL_Surface* done_button = NULL;
  SDL_Surface *NEW = NULL, *REMOVE = NULL, *DONE = NULL;
  SDL_Surface *NEW_white = NULL, *REMOVE_white = NULL, *DONE_white = NULL;
  //this is text:
  SDL_Surface *directions[5] = {NULL};
	//buttons for left + right
  static SDL_Surface *left = NULL, *right = NULL;
  static SDL_Rect leftRect, rightRect;

  SDL_Rect directions_Rect[5];
  SDL_Rect button_rect[3];
  SDL_Rect button_text_rect[3]; 

  int stop = 0;
  int loc = 0;
  int old_loc = 1;
  int selected_btn = -1;
  int old_selected_btn = -1;
  int initial_announce = 1;
  int num_lists = 0;
  int i, j = 0;
  int redraw = 0;
  int change = 0;


  //Arrays for the list of editable word lists:
  char file_names[MAX_WORD_LISTS][FNLEN];  //names of the files containing lists
  char list_titles[MAX_WORD_LISTS][MAX_WORD_SIZE+1]; //text list name to be displayed
  //Surfaces of list_titles[] rendered for graphical display:
  SDL_Surface* white_titles_surf[MAX_WORD_LISTS + 1] = {NULL};  //unselected titles - white lettering; 
  SDL_Surface* yellow_titles_surf[MAX_WORD_LISTS + 1] = {NULL}; //selected titles - yellow lettering
  // Rects where list names will be drawn on screen:
  static SDL_Rect titleRects[8];

  SDL_Surface *max_title_size = NULL; //using this to figure out size of wordlist name

  //Temporary holders and ptrs used while scanning list directory:
  char wordsDir[FNLEN];
  char fn[FNLEN];                             
  FILE* fp = NULL;
  DIR* lists_dir = NULL;
  struct dirent* list_dirent = NULL;

  /* First part - scan through our word list directory and create lists */
  /* of the filenames and titles (first lines in files).                */
  /* NOTE we could use scandir() to do almost all of this as we do      */
  /* in tuxmath.                                                        */


  //Try to open a directory for modifiable word lists:
  get_editor_words_dir(wordsDir, sizeof(wordsDir));
  lists_dir = opendir(wordsDir);

  if (!lists_dir)
  {
    fprintf(stderr, "ChooseListToEdit() - cannot open custom word list directory!\n");
    return;
  }

  //Now scan through directory and gather file names and list titles:
  while (1)
  {
    list_dirent = readdir(lists_dir);
    if (!list_dirent)
      break;

   /* we ignore any hidden file and CVS */

    if (list_dirent->d_name[0] == '.') 
      continue;

    if (strcmp("CVS", list_dirent->d_name) == 0)
      continue;

    /* must have at least .txt at the end */
    if (strlen(list_dirent->d_name) < 5)
      continue;

    if (strcmp(&list_dirent->d_name[strlen(list_dirent->d_name) -4 ],".txt"))
      continue;

    snprintf(fn, FNLEN, "%s/%s" , wordsDir, list_dirent->d_name); 

    /* CheckFile() returns 2 if dir, 1 if file, 0 if neither: */
    if (CheckFile(fn) == 1)
    {
      /* We know it opens safely because CheckFile() returned 1 */
      fp = fopen(fn,"r");
      /* HACK: we should get the names from file :) */
      if (EOF ==fscanf(fp, "%[^\n]\n", list_titles[num_lists]))
        continue;
      /* Make sure list title is capitalized: */
      list_titles[num_lists][0] = toupper(list_titles[num_lists][0]);
      fclose(fp);
      strncpy(file_names[num_lists++], list_dirent->d_name, FNLEN-1);
    }
  }
  closedir(lists_dir);




  /* Render SDL_Surfaces of title text for later blitting: */
  for (i = 0; i < num_lists; i++)
  {
    white_titles_surf[i] = BlackOutline(list_titles[i], DEFAULT_MENU_FONT_SIZE, &white);
    yellow_titles_surf[i] = BlackOutline(list_titles[i], DEFAULT_MENU_FONT_SIZE, &yellow);
  }
 
  /* Render text and instructions */
  directions[0] = BlackOutline(_("Word List Editor"), 20, &yellow);
  directions[1] = BlackOutline(_("To add a new word list, click the 'NEW' button"), 11, &white);
  directions[2] = BlackOutline(_("To remove a word list, select the wordlist with the arrow buttons, then click the 'REMOVE' button or the 'DELETE' key"), 11, &white);
  directions[3] = BlackOutline(_("To edit a word list, select the wordlist with the arrow buttons, then press the 'RETURN' key"), 11, &white);
  directions[4] = BlackOutline(_("To exit Word List Editor, press the 'ESC' key, or click on the 'DONE' button"), 11, &white);	

  max_title_size = BlackOutline(gettext_noop("WWWWWWWWW"), DEFAULT_MENU_FONT_SIZE, &yellow);

  NEW = BlackOutline(_("NEW"), 25, &yellow);
  DONE = BlackOutline(_("DONE"), 25, &yellow);
  REMOVE = BlackOutline(_("REMOVE"), 25, &yellow);
  NEW_white = BlackOutline(_("NEW"), 25, &white);
  DONE_white = BlackOutline(_("DONE"), 25, &white);
  REMOVE_white = BlackOutline(_("REMOVE"), 25, &white);

  /* Load image of new/remove/done buttons: */
  new_button = LoadImage("wordlist_button.png", IMG_ALPHA);
  remove_button = LoadImage("wordlist_button.png", IMG_ALPHA);
  done_button = LoadImage("wordlist_button.png", IMG_ALPHA);

	/*Load image for left and right buttons: */
  left = LoadImage("left.png", IMG_ALPHA);
  right = LoadImage("right.png", IMG_ALPHA);
  LoadBothBkgds("title/menu_bkg.jpg");

  LOG( "ChooseFile() - drawing screen\n");


  /* Draw the initial text and images that won't change as list is examined: */
  directions_Rect[0].x = screen->w/2 - (directions[0]->w/2);
  directions_Rect[0].y = 10;
  directions_Rect[0].w = directions[0]->w;
  directions_Rect[0].h = directions[0]->h;

  j = 30;

  for (i = 1; i < 5; i++)
  {
    j += 20;
    directions_Rect[i].x = screen->w/2 - (directions[i]->w/2);
    directions_Rect[i].y = j;
    directions_Rect[i].w = directions[i]->w;
    directions_Rect[i].h = directions[i]->h;
  }

  button_rect[New].x = screen->w - new_button->w - 20; 
  button_rect[New].y = screen->h/3;
  button_text_rect[New].x = screen->w - new_button->w - 20 + (new_button->w/2 - NEW->w/2); 
  button_text_rect[New].y = screen->h/3 + (NEW->h/2);

  button_rect[Remove].x = button_rect[New].x;
  button_rect[Remove].y = button_rect[New].y + remove_button->h + 10;
  button_text_rect[Remove].x = screen->w - remove_button->w - 20 + (remove_button->w/2 - REMOVE->w/2); 
  button_text_rect[Remove].y =  button_text_rect[New].y + remove_button->h + 10;

  button_rect[Done].x = button_rect[Remove].x;
  button_rect[Done].y = button_rect[Remove].y + done_button->h + 10;
  button_text_rect[Done].x = screen->w - done_button->w - 20 + (done_button->w/2 - DONE->w/2); 
  button_text_rect[Done].y = button_text_rect[Remove].y + done_button->h + 10;

  leftRect.w = left->w;
  leftRect.h = left->h;
  leftRect.x = screen->w/10 - (leftRect.w/2);
  leftRect.y = 415;

  rightRect.w = right->w;
  rightRect.h = right->h;
  rightRect.x = screen->w/10 + 100 - (rightRect.w/2);
  rightRect.y = 415;


  /* set initial rect sizes */
  titleRects[0].y = screen->h / 3 + (max_title_size->h/2);
  titleRects[0].w = max_title_size->w;
  titleRects[0].h = max_title_size -> h; 
  titleRects[0].x = screen->w / 10;

  for (i = 1; i < 8; i++)
  {
    titleRects[i].y = titleRects[i-1].y + 30;
    titleRects[i].w = titleRects[i].h = 0;
    titleRects[i].x = screen->w / 10;
  }

  T4K_PresentScreen();
  
  /* Event loop for this screen: */
  while (!stop)
  {

    /* Handle user input: */
    while (SDL_PollEvent(&event))
    {
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
          exit(0);
          break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN: 
          if (inRect(leftRect, event.button.x, event.button.y)) 
            if (loc - (loc % 8) - 8 >= 0) 
            {
              loc = loc - (loc % 8) - 8;
              break;
            }

          if (inRect(rightRect, event.button.x, event.button.y)) 
            if (loc - (loc % 8) + 8 < num_lists)
            {
              loc = loc - (loc % 8) + 8;
              break;
            }

          if (inRect(button_rect[New], event.button.x, event.button.y)) 
          {
            change = CreateNewWordList();			
            if (!change)
              redraw = 1;
          }

          if (inRect(button_rect[Remove], event.button.x, event.button.y))
          {
            //pop up something?
            if (ChooseRemoveList(list_titles[loc], file_names[loc]))
              change = 1;
            redraw = 1;
          }

          if (inRect(button_rect[Done], event.button.x, event.button.y)) 
          {
            stop = 1; 
            break;
          }
          break;

        case SDL_EVENT_KEY_DOWN:
          if (event.key.key == SDLK_BACKSPACE)
          {
            //Remove wordlist
            if (ChooseRemoveList(list_titles[loc], file_names[loc]))
              change = 1;
            redraw = 1;
          }

          if (event.key.key == SDLK_ESCAPE)
          {
            stop = 1; 
            break; 
          }

          if (event.key.key == SDLK_TAB)
          {
            if (event.key.mod & SDL_KMOD_SHIFT)
              selected_btn = (selected_btn <= 0) ? Done : (selected_btn - 1);
            else
              selected_btn = (selected_btn < 0) ? New : ((selected_btn + 1) % 3);

            if (selected_btn == New)
              T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("New"));
            else if (selected_btn == Remove)
              T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Remove"));
            else if (selected_btn == Done)
              T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _("Done"));
            redraw = 1;
            break;
          }

          // User going to actual word editing or activating Tab-selected button:
          if ((event.key.key == SDLK_RETURN)
           || (event.key.key == SDLK_SPACE))
          {
            if (selected_btn == New)
            {
              change = CreateNewWordList();
              if (!change)
                redraw = 1;
            }
            else if (selected_btn == Remove)
            {
              if (ChooseRemoveList(list_titles[loc], file_names[loc]))
                change = 1;
              redraw = 1;
            }
            else if (selected_btn == Done)
            {
              stop = 1;
            }
            else
            {
              EditWordList(file_names[loc]);
              loc = 0;
              redraw = 1;
            }
            break;
          }
          // Go to top of previous page:
          if ((event.key.key == SDLK_LEFT)
           || (event.key.key == SDLK_PAGEUP))
          {
            selected_btn = -1;
            if (loc - (loc % 8) - 8 >= 0)
              loc = loc - (loc % 8) - 8;
          }
          // Go to top of next page:
          if ((event.key.key == SDLK_RIGHT)
           || (event.key.key == SDLK_PAGEDOWN))
          {
            selected_btn = -1;
            if (loc - (loc % 8) + 8 < num_lists)
              loc = (loc - (loc % 8) + 8);
          }

          if (event.key.key == SDLK_UP)
          {
            selected_btn = -1;
            if (loc > 0)
              loc--;
          }

          if (event.key.key == SDLK_DOWN)
          {
            selected_btn = -1;
            if (loc + 1 < num_lists)
              loc++;
          }
      }
    }  //End of user event handling

    /* reload the list if it has been changed */
    if (change)
    {
      num_lists = 0;
      //Try to open directory for modifiable word lists:
      sprintf(fn , "%s" , wordsDir);
      lists_dir = opendir(fn);

      if (!lists_dir)
      {
        LOG("ChooseListToEdit() - cannot open custom word list directory!\n");
        return;
      }

      //FIXME we should use scandir() for this - DSB
      //Now scan through directory and gather file names and list titles:
      while (1)
      {
        list_dirent = readdir(lists_dir);
        if (!list_dirent)
          break;

        /* we ignore any hidden file and CVS */
        if (list_dirent->d_name[0] == '.') 
          continue;
        if (strcmp("CVS", list_dirent->d_name) == 0)
          continue;

        snprintf(fn, FNLEN, "%s/%s" , wordsDir, list_dirent->d_name); 

        /* CheckFile() returns 2 if dir, 1 if file, 0 if neither: */
        if (CheckFile(fn) == 1)
        {
          /* We know it opens safely because CheckFile() returned 1 */
          fp = fopen(fn,"r");
          /* HACK: we should get the names from file :) */
          if (EOF ==fscanf(fp, "%[^\n]\n", list_titles[num_lists]))
            continue;
          /* Make sure list title is capitalized: */
          list_titles[num_lists][0] = toupper(list_titles[num_lists][0]);
          fclose(fp);
          strncpy(file_names[num_lists++], list_dirent->d_name, FNLEN-1);
        }
      }
      closedir(lists_dir);


      /* Free old surfaces to prevent memory leak */
      for (i = 0; i < MAX_WORD_LISTS; i++)
      {
        if (white_titles_surf[i])
        {
          SDL_FreeSurface(white_titles_surf[i]);
          white_titles_surf[i] = NULL;
        }
        if (yellow_titles_surf[i])
        {
          SDL_FreeSurface(yellow_titles_surf[i]);
          yellow_titles_surf[i] = NULL;
        }
      }

      /* Render SDL_Surfaces of title text for later blitting: */
      for (i = 0; i < num_lists; i++)
      {
        white_titles_surf[i] = BlackOutline(list_titles[i],
                                            DEFAULT_MENU_FONT_SIZE, &white);
        yellow_titles_surf[i] = BlackOutline(list_titles[i],
                                            DEFAULT_MENU_FONT_SIZE, &yellow);
      }

      change = 0;	
      redraw = 1;
    }



    /* Redraw if a different menu entry is selected: */
    if (old_loc != loc || old_selected_btn != selected_btn || redraw == 1)
    {
      int start;

      if(CurrentBkgd())
        SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL);

      /*FIXME: simplify this into a function*/
      for (i = 0; i < 5; i++)
        SDL_BlitSurface( directions[i], NULL, screen, &directions_Rect[i]);

      SDL_BlitSurface(new_button, NULL, screen, &button_rect[New]);
      SDL_BlitSurface((selected_btn == New) ? NEW : NEW_white, NULL, screen, &button_text_rect[New]);
      SDL_BlitSurface(remove_button, NULL, screen, &button_rect[Remove]);
      SDL_BlitSurface((selected_btn == Remove) ? REMOVE : REMOVE_white, NULL, screen, &button_text_rect[Remove]);
      SDL_BlitSurface(done_button, NULL, screen, &button_rect[Done]);
      SDL_BlitSurface((selected_btn == Done) ? DONE : DONE_white, NULL, screen, &button_text_rect[Done]);

      start = loc - (loc % 8);

      for (i = start; i < MIN (start + 8, num_lists); i++)
      {
        //titleRects[i % 8].x = 320 - (white_titles_surf[i]->w/2);
        if (i == loc)
          SDL_BlitSurface(yellow_titles_surf[loc], NULL, screen, &titleRects[i % 8]);
        else
          SDL_BlitSurface(white_titles_surf[i], NULL, screen, &titleRects[i % 8]);
      }

      /* --- draw right and left arrow buttons --- */
      if (start > 0) 
        SDL_BlitSurface( left, NULL, screen, &leftRect );
      if (start + 8 < num_lists) 
        SDL_BlitSurface(right, NULL, screen, &rightRect);

      T4K_PresentScreen();

      if (initial_announce)
      {
        initial_announce = 0;
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s.", _("Word List Editor"));
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.", _("To add a new word list, click the 'NEW' button"));
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.", _("To remove a word list, select the wordlist with the arrow buttons, then click the 'REMOVE' button or the 'DELETE' key"));
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.", _("To edit a word list, select the wordlist with the arrow buttons, then press the 'RETURN' key"));
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.", _("To exit Word List Editor, press the 'ESC' key, or click on the 'DONE' button"));
        if (loc >= 0 && loc < num_lists && list_titles[loc])
          T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s", _(list_titles[loc]));
      }
      else if (selected_btn == -1 && (old_loc != loc || old_selected_btn != selected_btn) &&
          loc >= 0 && loc < num_lists && list_titles[loc])
      {
        T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s", _(list_titles[loc]));
      }

      redraw = 0;
    }
    SDL_Delay(40);
    old_loc = loc;
    old_selected_btn = selected_btn;
  }

  /* Cleanup all dynamically-allocated memory: */

  /* NOTE pointers going out of scope so don't need to set them to NULL, */
  /* but we should do that if we move this into a cleanup function.      */
  /* --- clear graphics before quitting --- */ 
  for (i = 0; i < num_lists; i++)
  {
    if(white_titles_surf[i])
      SDL_FreeSurface(white_titles_surf[i]);
    if(yellow_titles_surf[i])
      SDL_FreeSurface(yellow_titles_surf[i]);
  }

  for (i = 0; i < 5; i ++)
  {
    if(directions[i])
      SDL_FreeSurface(directions[i]);
  }

  if(new_button)
    SDL_FreeSurface(new_button);
  if(remove_button)
    SDL_FreeSurface(remove_button);
  if(done_button)
    SDL_FreeSurface(done_button);
  if(NEW)
    SDL_FreeSurface(NEW);
  if(REMOVE)
    SDL_FreeSurface(REMOVE);
  if(DONE)
    SDL_FreeSurface(DONE);
  if(NEW_white)
    SDL_FreeSurface(NEW_white);
  if(REMOVE_white)
    SDL_FreeSurface(REMOVE_white);
  if(DONE_white)
    SDL_FreeSurface(DONE_white);
  if(left)
    SDL_FreeSurface(left);
  if(right)
    SDL_FreeSurface(right);
}


/* FIXME we already have a GenerateWordList() function in alphabet.c       */
/* that puts all the words from  a supplied file name into word_list[][] - */
/* let's not duplicate that code.                                          */
void EditWordList(char* words_file)
{
	/* Need to figure out how to handle empty lists */
  static SDL_Surface* white_words[MAX_NUM_WORDS] = {NULL};
  static SDL_Surface* yellow_words[MAX_NUM_WORDS] = {NULL};
  static SDL_Surface *left = NULL, *right = NULL;
  static SDL_Surface *wordlist_name = NULL;
  static SDL_Surface *title = NULL;
  static SDL_Surface *directions[4] = {NULL};
  static SDL_Rect directions_Rect[4];
  static SDL_Rect titleRect;
  static SDL_Rect leftRect, rightRect;
  static SDL_Rect wordlist_name_rect;
  SDL_Rect word_rects[8];
  int stop = 0;
  int loc = 0;
  int old_loc = 1;
  int redraw = 1;

  FILE* fp = NULL;

  int start, number_of_words = 0;
  int i, len, j = 0; 
  int listening_for_new_word = 0;
  char fn[FNLEN];
  char wordsDir[FNLEN];
  char words_in_list[MAX_NUM_WORDS][MAX_WORD_SIZE + 1];
  memset(words_in_list, 0, sizeof(words_in_list));

  wchar_t temp[MAX_WORD_SIZE + 1];

  // get appropriate directory
  get_editor_words_dir(wordsDir, sizeof(wordsDir));


  //We should be able to use GenerateWordList() in place of this next block:
  //NOTE: Works originally, but upon returning to editorlist, the word selected
  // is not there, since all words in the wordlist are deleted
  sprintf(fn , "%s/%s", wordsDir,  words_file);
  fp = fopen(fn,"r");
  number_of_words = 0;  

  //Doing this with fgets() rather than fscanf() because the line delimiter
  //may be either '\n' (Linux/Unix) or '\r' (Windows)
  if(fp)
  {
    char* p = NULL;
    while (fgets(words_in_list[number_of_words], MAX_WORD_SIZE, fp))
    {
      /* Get rid of \n or \r at end: */
      p = strchr(words_in_list[number_of_words], '\n');
      if(p)
        *p = '\0';
      p = strchr(words_in_list[number_of_words], '\r');
      if(p)
        *p = '\0';

      number_of_words++;

      DEBUGCODE{ fprintf(stderr, "Read word \"%s\" from file, number_of_words = %d\n",
                 words_in_list[number_of_words - 1], number_of_words); }
    }
  }
  fclose(fp);
  fp = NULL;

  /* Prepare needed SDL_Surfaces: */

  /* Render the words in white and yellow: */
  for (i = 0; i < number_of_words-1; i++)
  {
    white_words[i] = BlackOutline(words_in_list[i+1], DEFAULT_MENU_FONT_SIZE, &white);
    yellow_words[i] = BlackOutline(words_in_list[i+1], DEFAULT_MENU_FONT_SIZE, &yellow);
  }

  left = LoadImage("left.png", IMG_ALPHA);
  right = LoadImage("right.png", IMG_ALPHA);
  title = BlackOutline(_("Word List Editor:"), 20, &yellow);
  wordlist_name = BlackOutline(words_in_list[0], 25, &white);

  directions[0] = BlackOutline(_("To add a word, press 'RETURN' and start typing"), 11, &white); 
  directions[1] = BlackOutline(_("To edit a word, select the word using the arrow buttons and continue typing"), 11, &white); 
  directions[2] = BlackOutline(_("To delete a character, select the word you want to edit and press the 'DELETE' key"), 11, &white); 
  directions[3] = BlackOutline(_("To exit and save the word list, press 'ESC'"), 11, &white); 

  /* FIXME these need to be scaled to screen size */
  /* Set up SDL_Rect locations for later blitting: */
  leftRect.w = left->w;
  leftRect.h = left->h;
  leftRect.x = screen->w/10 - (leftRect.w/2);
  leftRect.y = 415;

  rightRect.w = right->w;
  rightRect.h = right->h;
  rightRect.x = screen->w/10 + 100 - (rightRect.w/2);
  rightRect.y = 415;

  word_rects[0].y = screen->h / 3;
  word_rects[0].w = word_rects[0].h = 0;
  word_rects[0].x = screen->w / 10;

  for (i = 1; i < 8; i++)
  {
    word_rects[i].y = word_rects[i - 1].y + 30;
    word_rects[i].w = word_rects[i].h = 0;
    word_rects[i].x = screen->w / 10;
  }

  j = 10;
  titleRect.x = screen->w/2 - (title->w/2);
  titleRect.y = j;
  titleRect.w = title->w;
  titleRect.h = title->w;

  j += 30;
  wordlist_name_rect.w = wordlist_name->w;
  wordlist_name_rect.h = wordlist_name->h;
  wordlist_name_rect.y = j;
  wordlist_name_rect.x = screen->w/2 - wordlist_name->w/2;

  j = 50;
  for ( i = 0; i < 4; i++)
  {
    j += 20;
    directions_Rect[i].y = j;
    directions_Rect[i].x = screen->w/2 - directions[i]->w/2;
    directions_Rect[i].w = directions[i]->w;
    directions_Rect[i].h = directions[i]->h;
  }


  /* Main event loop for word editor: */
  TuxInput_BeginSession(T4K_GetWindow(), NULL, false);
  while (!stop) 
  {
    while (SDL_PollEvent(&event)) 
    {
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
        {
          exit(0);
          break;
        }

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        { 
          if (inRect(leftRect, event.button.x, event.button.y)) 
            if (loc - (loc % 8) - 8 >= 0) 
            {
              loc = loc - (loc % 8) - 8;
              break;
            }

          if (inRect(rightRect, event.button.x, event.button.y)) 
            if (loc - (loc % 8) + 8 < number_of_words)
            {
              loc = loc - (loc % 8) + 8;
              break;
            }

          for (i = 0; (i < 8) && (loc - (loc % 8) + i < number_of_words); i++)
          {
            if (inRect(word_rects[i], event.motion.x, event.motion.y))
            {
              loc = loc - (loc % 8);
               break;
            }

          }
          break;
        }

        case SDL_EVENT_TEXT_INPUT:
        {
          wchar_t decoded[64];
          size_t decoded_len = TuxInput_TranslateInput(event.text.text, decoded, 64);

          for (size_t d = 0; d < decoded_len; d++)
          {
            if (listening_for_new_word || number_of_words <= 1)
            {
              loc = (number_of_words > 0) ? (number_of_words - 1) : 0;
              if (number_of_words == 0)
                number_of_words = 2;
              else
                number_of_words++;
              words_in_list[loc + 1][0] = '\0';
              listening_for_new_word = 0;
              len = 0;
            }
            else
            {
              len = ConvertFromUTF8(temp, words_in_list[loc + 1], MAX_WORD_SIZE);
            }
            if (len < MAX_WORD_SIZE - 1)
            {
              temp[len] = decoded[d];
              temp[len + 1] = 0;
              ConvertToUTF8(temp, words_in_list[loc + 1], MAX_WORD_SIZE);

              if (white_words[loc]) SDL_FreeSurface(white_words[loc]);
              if (yellow_words[loc]) SDL_FreeSurface(yellow_words[loc]);
              white_words[loc] = BlackOutline(words_in_list[loc + 1],
                                              DEFAULT_MENU_FONT_SIZE, &white);
              yellow_words[loc] = BlackOutline(words_in_list[loc + 1],
                                              DEFAULT_MENU_FONT_SIZE, &yellow);
              redraw = 1;
            }
          }
          break;
        }

        case SDL_EVENT_KEY_DOWN:
        {
          if (event.key.key == SDLK_BACKSPACE)
          {
            redraw = 1;
            len = ConvertFromUTF8(temp, words_in_list[loc+1], MAX_WORD_SIZE); 
            if (len > 1 && number_of_words > 1)
            {                               
              // remove the last character from the string
              temp[len - 1] = temp[len];
              len = ConvertToUTF8(temp, words_in_list[loc+1], MAX_WORD_SIZE);
              if (white_words[loc]) SDL_FreeSurface(white_words[loc]);
              if (yellow_words[loc]) SDL_FreeSurface(yellow_words[loc]);
              white_words[loc] = BlackOutline(words_in_list[loc+1], DEFAULT_MENU_FONT_SIZE, &white );
              yellow_words[loc] = BlackOutline(words_in_list[loc+1], DEFAULT_MENU_FONT_SIZE, &yellow);  
            }
            else
            {
              // we have to remove the word from the list //
              DEBUGCODE
              {
                fprintf(stderr, "The number of words is %i\n", number_of_words);
                fprintf(stderr, "The length is %i \n", len);
              }

              if (number_of_words > 1)
              {
                int x = 0;
                number_of_words --;

                DEBUGCODE
                { fprintf(stderr, "There are current: %i words\n", number_of_words); }

                for(x = loc; x <= number_of_words-1; x++)
                {
                  if(x < number_of_words-1)
                  {
                    len = ConvertFromUTF8(temp, words_in_list[x+2], MAX_WORD_SIZE);

                    DEBUGCODE
                    {
                      fprintf(stderr, "X = %i\n", x);
                      fprintf(stderr, "loc = %i\n", loc);
                      fprintf(stderr, "word in list = %s\n", words_in_list[x+2]);
                    }

                    len = ConvertToUTF8(temp, words_in_list[x+1], MAX_WORD_SIZE);

                    DEBUGCODE
                    { fprintf(stderr, "word in list = %s\n", words_in_list[x+1]); }

                    if (white_words[x]) SDL_FreeSurface(white_words[x]);
                    if (yellow_words[x]) SDL_FreeSurface(yellow_words[x]);
                    white_words[x] = BlackOutline(words_in_list[x+1],
                                                  DEFAULT_MENU_FONT_SIZE, &white ); 
                    yellow_words[x] = BlackOutline(words_in_list[x+1],
                                                   DEFAULT_MENU_FONT_SIZE, &yellow);
                  }
                  else
                  {
                    if (white_words[x]) SDL_FreeSurface(white_words[x]);
                    if (yellow_words[x]) SDL_FreeSurface(yellow_words[x]);
                    white_words[x] = NULL;
                    yellow_words[x] = NULL;
                  }
                }


                if (loc == number_of_words)
                  loc --;

                DEBUGCODE
                { fprintf(stderr, "There are current: %i words\n", number_of_words); }
              }

              if (white_words[loc]) SDL_FreeSurface(white_words[loc]);
              if (yellow_words[loc]) SDL_FreeSurface(yellow_words[loc]);
              white_words[loc] = BlackOutline(words_in_list[loc+1],
                                              DEFAULT_MENU_FONT_SIZE, &white );
              yellow_words[loc] = BlackOutline(words_in_list[loc+1],
                                               DEFAULT_MENU_FONT_SIZE, &yellow);	

              //handle deletion of words better, right now don't really do that
            }
            break;
          }  // end of handling of SDLK_BACKSPACE

          if (event.key.key == SDLK_ESCAPE) 
          {
            stop = 1;
            break; 
          }

          if ((event.key.key == SDLK_LEFT)
           || (event.key.key == SDLK_PAGEUP))
          {
            if (loc - (loc % 8) - 8 >= 0)
              loc = loc - (loc % 8) - 8;
            DEBUGCODE
            { fprintf(stderr, "loc  = %i\n", loc); }
            break;
          }

          if ((event.key.key == SDLK_RIGHT)
           || (event.key.key == SDLK_PAGEDOWN))
          {
            if (loc - (loc % 8) + 8 < number_of_words-1)
              loc = (loc - (loc % 8) + 8);
            DEBUGCODE
            { fprintf(stderr, "loc  = %i\n", loc); }
            break;
          }

          if (event.key.key == SDLK_UP)
          {
            if (loc > 0)
              loc--;
            DEBUGCODE
            { fprintf(stderr, "loc  = %i\n", loc); }
            break;
          }

          if (event.key.key == SDLK_DOWN)
          {
            if (loc + 1 < number_of_words - 1)
              loc++;
            DEBUGCODE
            { fprintf(stderr, "loc  = %i\n", loc); }
            break;
          }

          if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
          {
            DEBUGCODE
            { fprintf(stderr, "number of words: %i", number_of_words); }

            if (number_of_words < MAX_NUM_WORDS)
              listening_for_new_word = 1;
            else
              LOG("Couldn't add new word, this wordlist is full.\n");
          }
          break;
        }  // end of CASE SDL_EVENT_KEY_DOWN:
      }  // end of 'switch (event.type)'
    }  // End of 'while (SDL_PollEvent(&event))' loop

    /* Redraw screen only when selection or list content changed: */
    if (!stop && (redraw || old_loc != loc))
    {
      SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL );
      start = loc - (loc % 8);
      for (i = start; i < MIN(start + 8, number_of_words-1); i++)
      {
        word_rects[i % 8].x = screen->w / 10;
        if (i == loc)
          SDL_BlitSurface(yellow_words[loc], NULL, screen, &word_rects[i % 8]);
        else
          SDL_BlitSurface(white_words[i], NULL, screen, &word_rects[i % 8]);
      }

      for(i = 0; i < 4; i++)
        SDL_BlitSurface(directions[i], NULL, screen, &directions_Rect[i]);

      SDL_BlitSurface(title, NULL, screen, &titleRect);
      SDL_BlitSurface(wordlist_name, NULL, screen, &wordlist_name_rect);

      /* --- draw right and left arrow buttons --- */
      if (start > 0) 
        SDL_BlitSurface(left, NULL, screen, &leftRect);
      if (start + 8 < number_of_words-1) 
        SDL_BlitSurface(right, NULL, screen, &rightRect);

      T4K_PresentScreen();
      redraw = 0;
    }
    old_loc = loc;
    SDL_Delay(40);
  }  // End of 'while(!stop)' loop

  TuxInput_EndSession();

  /* End of main event loop */


  /*FIXME: somehow when this is first saved, there is a space between
  each of the new words in the saved file.  This is fixed upon reloading the
  word list*/

  /* Write changes to file, if possible: */
  LOG("In EditWordList(), about to write changes\n");
  fp = fopen(fn,"w");

  if (fp)
  { 
//    fseek(fp, 0, SEEK_SET);
    i = 0;
    while(i < number_of_words) 
    {
      fprintf(fp, "%s\n", words_in_list[i]);
      DEBUGCODE{ fprintf(stderr, "Writing \"%s\" to file\n", words_in_list[i]); }
      i++;
    }

    fclose(fp); 
    fp = NULL;
    LOG("In EditWordList(), changes written successfully\n");
  }
  else
  {
    DEBUGCODE
    { fprintf(stderr, "In EditWordList(), unable to open %s for writing\n", fn); }
  }

  /* --- clear graphics before quitting --- */ 
  for (i = 0; i < MAX_WORD_LISTS; i++)
  {
    if(white_words[i] != NULL)
    {
      SDL_FreeSurface(white_words[i]);
      white_words[i] = NULL;
    }
    if(yellow_words[i] != NULL)
    {
      SDL_FreeSurface(yellow_words[i]);
      yellow_words[i] = NULL;
    }
  }

  for (i = 0; i < 4; i ++)
  {
    if(directions[i])
      SDL_FreeSurface(directions[i]);
  }

  if(left)
    SDL_FreeSurface(left);
  if(right)
    SDL_FreeSurface(right);
  /* the pointers are going out of scope so we don't */
  /* have to worry about setting them to NULL              */
}              


/* "Private" functions */
int CreateNewWordList(void)
{
  int stop = 0;
  int save = 0;
  int len = 0; //len = length, 
  int i = 0; //i = checks for keydown
  int redraw = 1;
  int selected_btn = -1; /* -1 = none, 0 = OK, 1 = CANCEL */
  SDL_Surface* OK_button = NULL;
  SDL_Surface* CANCEL_button = NULL;
  SDL_Surface *OK = NULL, *CANCEL = NULL;
  SDL_Surface *OK_white = NULL, *CANCEL_white = NULL;
  SDL_Surface *NewWordlist = NULL;
  SDL_Surface *Direction1 = NULL;
  SDL_Surface *Direction2 = NULL;
  SDL_Rect OK_rect; 
  SDL_Rect CANCEL_rect;
  SDL_Rect OK_rect_text; 
  SDL_Rect CANCEL_rect_text;
  SDL_Rect Text;
  SDL_Rect Directions_rect;
  FILE* fp = NULL;
  char fn[FNLEN];
  char wordsDir[FNLEN];
  char wordlist[MAX_WORD_SIZE + 1];
  wchar_t temp[MAX_WORD_SIZE + 1];
  wordlist[0] = 0;

  LOG("Enter CreateNewWordList()\n");

  // get appropriate directory
  get_editor_words_dir(wordsDir, sizeof(wordsDir));


  //Creates a box thing, tells user to enter in name of list.  Click OK, or CANCEL
  //FIXME: Create a rect for user to enter stuff, and a pretty box to go around everything

  OK = BlackOutline(_("OK"), 25, &yellow);
  CANCEL = BlackOutline(_("CANCEL"), 25, &yellow);
  OK_white = BlackOutline(_("OK"), 25, &white);
  CANCEL_white = BlackOutline(_("CANCEL"), 25, &white);
  OK_button = LoadImage("wordlist_button.png", IMG_ALPHA);
  CANCEL_button = LoadImage("wordlist_button.png", IMG_ALPHA);
  Direction1 = BlackOutline(_("Create a New Wordlist"), 20, &yellow);
  Direction2 = BlackOutline(_("Type the name of your new wordlist and press 'ok' or 'RETURN' to save"), 12, &white);

  SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL);

  Directions_rect.x = screen->w/2 - Direction1->w/2; 
  Directions_rect.y = screen->h/3;
  SDL_BlitSurface(Direction1, NULL, screen, &Directions_rect);

  Directions_rect.x = screen->w/2 - Direction2->w/2; 
  Directions_rect.y += 30;
  SDL_BlitSurface(Direction2, NULL, screen, &Directions_rect);

  OK_rect.x = screen->w/4; OK_rect.y = screen->h/3 * 2;
  SDL_BlitSurface(OK_button, NULL, screen, &OK_rect);
  OK_rect_text.x = screen->w/4 + (OK_button->w/2) - OK->w/2;
  OK_rect_text.y =  screen->h/3 * 2 + (OK -> h/2);
  SDL_BlitSurface(OK_white, NULL, screen, &OK_rect_text);

  CANCEL_rect.x = screen->w/4 * 2; CANCEL_rect.y = screen->h/3 * 2;
  SDL_BlitSurface(CANCEL_button, NULL, screen, &CANCEL_rect);
  CANCEL_rect_text.x = screen->w/4 * 2 + (CANCEL_button->w/2 - CANCEL->w/2);
  CANCEL_rect_text.y =  screen->h/3 * 2 + (CANCEL->h/2);
  SDL_BlitSurface(CANCEL_white, NULL, screen, &CANCEL_rect_text);

  Text.y = screen->h / 2;
  Text.w = Text.h =  0; 
  Text.x = screen->w /2;

  T4K_PresentScreen();

  T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s.", _("Create a New Wordlist"));
  T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, APPEND, "%s.", _("Type the name of your new wordlist and press 'ok' or 'RETURN' to save"));

  /*Main Loop*/
  TuxInput_BeginSession(T4K_GetWindow(), NULL, false);
  while (!stop)
  {
    while (SDL_PollEvent(&event)) 
    {
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
          stop = 1;
          break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN: 
        {
          if (inRect(OK_rect, event.button.x, event.button.y)) 
          {
            if (len == 0)
            {
              LOG("Word list name needs non-zero length\n");
            }
            else
            {
              LOG("Save the wordlist\n");
              save = 1;
              stop = 1;	
            }
          }

          if (inRect(CANCEL_rect, event.button.x, event.button.y)) 
          {
            stop = 1;
            break;
          }
          break;
        }

        case SDL_EVENT_TEXT_INPUT:
        {
          wchar_t decoded[64];
          size_t decoded_len = TuxInput_TranslateInput(event.text.text, decoded, 64);

          len = ConvertFromUTF8(temp, wordlist, MAX_WORD_SIZE);
          for (size_t d = 0; d < decoded_len && len < MAX_WORD_SIZE - 1; d++)
          {
            temp[len++] = decoded[d];
            temp[len] = 0;
          }
          len = ConvertToUTF8(temp, wordlist, MAX_WORD_SIZE);
          if (NewWordlist) SDL_FreeSurface(NewWordlist);
          NewWordlist = BlackOutline(wordlist, DEFAULT_MENU_FONT_SIZE, &yellow);
          redraw = 1;
          break;
        }

        case SDL_EVENT_KEY_DOWN:
        {
          switch (event.key.key)
          {
            case SDLK_BACKSPACE:
              len = ConvertFromUTF8(temp, wordlist, MAX_WORD_SIZE);
              if (len < 1)
              {
                LOG("There are no letters to delete\n");
              }
              else
              {
                temp[len - 1] = temp[len];
                len = ConvertToUTF8(temp, wordlist, MAX_WORD_SIZE);
                if (NewWordlist) SDL_FreeSurface(NewWordlist);
                NewWordlist = BlackOutline(wordlist, DEFAULT_MENU_FONT_SIZE, &yellow);
                redraw = 1;
                DEBUGCODE{ fprintf(stderr, "Word: %s\n", wordlist); }
              }
              break;

            case SDLK_ESCAPE:
              stop = 1;
              break;

            case SDLK_TAB:
              selected_btn = (selected_btn < 0) ? 0 : (1 - selected_btn);
              T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s",
                          (selected_btn == 0) ? _("OK") : _("Cancel"));
              redraw = 1;
              break;

            case SDLK_RETURN:  //does same thing as pressing OK (or Cancel if selected)
            case SDLK_KP_ENTER:
              if (selected_btn == 1)
              {
                stop = 1;
              }
              else if (len == 0)
              {
                LOG("Word list name needs non-zero length\n");
              }
              else
              {
                LOG("Save the wordlist\n");
                save = 1;
                stop = 1;
              }
              break;
            default:
              break;
          }
        }//end of Case SDL_EVENT_KEY_DOWN
      }//end of 'switch (event.type)'
    }  // End of 'while (SDL_PollEvent(&event))' loop

    /*Redraw Screen only when content changes*/
    if (!stop && redraw)
    {
      SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL );

      Directions_rect.x = screen->w/2 - Direction1->w/2; 
      Directions_rect.y = screen->h/3;
      SDL_BlitSurface(Direction1, NULL, screen, &Directions_rect);
      Directions_rect.x = screen->w/2 - Direction2->w/2; 
      Directions_rect.y += 30;
      SDL_BlitSurface(Direction2, NULL, screen, &Directions_rect);

      OK_rect.x = screen->w/4;
      OK_rect.y = screen->h/3 * 2;
      SDL_BlitSurface(OK_button, NULL, screen, &OK_rect);
      OK_rect_text.x = screen->w/4 + (OK_button->w/2) - OK->w/2;
      OK_rect_text.y =  screen->h/3 * 2 + (OK -> h/2);
      SDL_BlitSurface((selected_btn == 0) ? OK : OK_white, NULL, screen, &OK_rect_text);

      CANCEL_rect.x = screen->w/4 * 2; CANCEL_rect.y = screen->h/3 * 2;
      SDL_BlitSurface(CANCEL_button, NULL, screen, &CANCEL_rect);
      CANCEL_rect_text.x = screen->w/4 * 2 + (CANCEL_button->w/2 - CANCEL->w/2);
      CANCEL_rect_text.y =  screen->h/3 * 2 + (CANCEL->h/2);
      SDL_BlitSurface((selected_btn == 1) ? CANCEL : CANCEL_white, NULL, screen, &CANCEL_rect_text);

      Text.y = screen->h / 2;
      Text.w = Text.h =  0; 
      if (len > 0)
        Text.x = screen->w /2 - NewWordlist->w/2;
      else
        Text.x = screen->w /2;

      SDL_BlitSurface(NewWordlist, NULL, screen, &Text);

      T4K_PresentScreen();
      redraw = 0;
    }
    SDL_Delay(40);
  } // End of 'while(!stop)' loop

  TuxInput_EndSession();


  /* Creating file, if possible */
  if (save == 1)
  {
    sprintf(fn, "%s/%s.txt", wordsDir, wordlist);
    DEBUGCODE{ fprintf(stderr, "File to be saved: %s\n", fn); }

    fp = fopen(fn, "w");
    if(fp)
    {
      DEBUGCODE{ fprintf(stderr, "Opened File\n"); }
      fprintf(fp,"%s", wordlist);
      DEBUGCODE{ fprintf(stderr, "Wrote file\n"); }
      fclose(fp);	
      DEBUGCODE { fprintf(stderr, "Closed file\n"); }
    }
    else
    {
      fprintf(stderr, "Unable to create file: %s for writing\n", fn);
      save = 0;
    }
  }

  //we free stuff  
  if(OK_button)
    SDL_FreeSurface(OK_button);
  if(CANCEL_button)
    SDL_FreeSurface(CANCEL_button);
  if(OK)
    SDL_FreeSurface(OK);
  if(CANCEL)
    SDL_FreeSurface(CANCEL);
  if(OK_white)
    SDL_FreeSurface(OK_white);
  if(CANCEL_white)
    SDL_FreeSurface(CANCEL_white);
  if(NewWordlist)
    SDL_FreeSurface(NewWordlist);
  if(Direction1)
    SDL_FreeSurface(Direction1);
  if(Direction2)
    SDL_FreeSurface(Direction2);

//  OK = CANCEL = OK_button = CANCEL_button = NULL;
  return save;
}


int ChooseRemoveList(char *name, char *filename)
{
  LOG("Entering ChooseRemoveList()\n");

  int stop = 0;
  int result = 0;
  int selected_btn = -1; /* -1 = none, 0 = OK, 1 = NEVERMIND */
  int redraw = 1;
  SDL_Surface* OK_button = NULL;
  SDL_Surface* CANCEL_button = NULL;
  SDL_Surface* OK = NULL, *CANCEL = NULL;
  SDL_Surface* OK_white = NULL, *CANCEL_white = NULL;
  SDL_Surface* Directions = NULL;
  SDL_Surface* wordname = NULL;
  SDL_Rect wordname_rect;
  SDL_Rect Directions_rect;
  SDL_Rect OK_rect; 
  SDL_Rect CANCEL_rect;
  SDL_Rect OK_rect_text; 
  SDL_Rect CANCEL_rect_text;

  OK = BlackOutline(_("OK"), 25, &yellow);
  CANCEL = BlackOutline(_("NEVERMIND"), 25, &yellow);
  OK_white = BlackOutline(_("OK"), 25, &white);
  CANCEL_white = BlackOutline(_("NEVERMIND"), 25, &white);

  OK_button = LoadImage("wordlist_button.png", IMG_ALPHA);
  CANCEL_button = LoadImage("wordlist_button.png", IMG_ALPHA);

  Directions = BlackOutline(_("Do you want to delete this wordlist:"), 18, &white);
  wordname = BlackOutline(name, 18, &white);

  SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL);

  OK_rect.x = screen->w/4; OK_rect.y = screen->h/3 * 2;
  SDL_BlitSurface(OK_button, NULL, screen, &OK_rect);
  OK_rect_text.x = screen->w/4 + (OK_button->w/2) - OK->w/2;
  OK_rect_text.y =  screen->h/3 * 2 + (OK -> h/2);
  SDL_BlitSurface(OK_white, NULL, screen, &OK_rect_text);

  CANCEL_rect.x = screen->w/4 * 2;
  CANCEL_rect.y = screen->h/3 * 2;
  SDL_BlitSurface(CANCEL_button, NULL, screen, &CANCEL_rect);
  CANCEL_rect_text.x = screen->w/4 * 2 + (CANCEL_button->w/2 - CANCEL->w/2);
  CANCEL_rect_text.y =  screen->h/3 * 2 + (CANCEL->h/2);
  SDL_BlitSurface(CANCEL_white, NULL, screen, &CANCEL_rect_text);

  Directions_rect.x = screen->w/2 - (Directions->w/2);
  Directions_rect.y = screen->h/3;
  SDL_BlitSurface(Directions, NULL, screen, &Directions_rect);

  wordname_rect.x = screen->w/2 - (wordname->w/2);
  wordname_rect.y = screen->h/3 + 30;
  SDL_BlitSurface(wordname, NULL, screen, &wordname_rect);

  T4K_PresentScreen();

  T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s %s",
              _("Do you want to delete this wordlist:"), name ? _(name) : "");

  while (!stop) 
  {
    while (SDL_PollEvent(&event)) 
    {
      switch (event.type)
      {
        case SDL_EVENT_QUIT:
          exit(0);
          break;

        case SDL_EVENT_MOUSE_BUTTON_DOWN: 
          if (inRect(OK_rect, event.button.x, event.button.y)) 
          {
            RemoveList(filename);
            result = 1;	
            stop = 1;
          }
          if (inRect(CANCEL_rect, event.button.x, event.button.y))
          {
            result = 0;
            stop = 1;
          }
          break;

        case SDL_EVENT_KEY_DOWN:
          if (event.key.key == SDLK_ESCAPE)
          {
            result = 0;
            stop = 1;
          }
          else if (event.key.key == SDLK_TAB ||
                   event.key.key == SDLK_LEFT ||
                   event.key.key == SDLK_RIGHT)
          {
            selected_btn = (selected_btn < 0) ? 0 : (1 - selected_btn);
            T4K_Tts_say(DEFAULT_VALUE, DEFAULT_VALUE, INTERRUPT, "%s",
                        (selected_btn == 0) ? _("OK") : _("Nevermind"));
            redraw = 1;
          }
          else if (event.key.key == SDLK_RETURN || event.key.key == SDLK_KP_ENTER)
          {
            if (selected_btn == 0)
            {
              RemoveList(filename);
              result = 1;
              stop = 1;
            }
            else if (selected_btn == 1)
            {
              result = 0;
              stop = 1;
            }
          }
          break;

        default: {}
      }
    }

    if (!stop && redraw)
    {
      SDL_BlitSurface(CurrentBkgd(), NULL, screen, NULL);
      SDL_BlitSurface(OK_button, NULL, screen, &OK_rect);
      SDL_BlitSurface((selected_btn == 0) ? OK : OK_white, NULL, screen, &OK_rect_text);
      SDL_BlitSurface(CANCEL_button, NULL, screen, &CANCEL_rect);
      SDL_BlitSurface((selected_btn == 1) ? CANCEL : CANCEL_white, NULL, screen, &CANCEL_rect_text);
      SDL_BlitSurface(Directions, NULL, screen, &Directions_rect);
      SDL_BlitSurface(wordname, NULL, screen, &wordname_rect);

      T4K_PresentScreen();
      redraw = 0;
    }
    SDL_Delay(40);
  }/*end user event handling **/

  //we free stuff
  SDL_FreeSurface(OK_button);
  SDL_FreeSurface(CANCEL_button);
  SDL_FreeSurface(OK);
  SDL_FreeSurface(CANCEL);
  SDL_FreeSurface(OK_white);
  SDL_FreeSurface(CANCEL_white);
  SDL_FreeSurface(Directions);
  SDL_FreeSurface(wordname);
  OK = CANCEL = OK_button = CANCEL_button = NULL;

  return result;
}


int RemoveList(char* words_file)
{
  char fn[FNLEN];
  char wordsDir[FNLEN];
  LOG("Enter RemoveList()\n");
  // get appropriate directory
  get_editor_words_dir(wordsDir, sizeof(wordsDir));

  sprintf(fn , "%s/%s" , wordsDir, words_file);

  DEBUGCODE{ fprintf(stderr, "Remove file %s\n", fn); }

  if (remove(fn) != 0 )
  {
    fprintf(stderr, "Error deleting file: %s\n", fn);
    return 0; //no change
  }

  DEBUGCODE{ fprintf(stderr, "File %s successfully deleted\n", fn); }
  return 1; //change made
}
