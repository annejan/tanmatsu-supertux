# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# What is built of the unchanged SuperTux 0.1.3 (supertux-0.1.3/src), for the
# badge (CMakeLists.txt) and for a PC (host/CMakeLists.txt). Some files are
# copied into the build folder with a change; the folder stays as it is.

set(SX_BASE ${CMAKE_CURRENT_LIST_DIR})
set(SX_SRC ${SX_BASE}/supertux-0.1.3/src)

# leveleditor.cpp and button.cpp: the level editor needs a mouse and a
# picture of 640x480, and is not in the port. bitmask.cpp: nothing uses it.
# texture.cpp and screen.cpp: port/sx_texture.cpp and port/sx_screen.cpp.
# high_scores.cpp: nothing calls it.
set(SX_CHANGED configfile.cpp gameloop.cpp gameobjs.cpp lispreader.cpp menu.cpp mousecursor.cpp
    setup.cpp supertux.cpp text.cpp title.cpp world.cpp worldmap.cpp)
file(GLOB SX_SRCS ${SX_SRC}/*.cpp)
list(FILTER SX_SRCS EXCLUDE REGEX "/(leveleditor|button|bitmask|texture|screen|high_scores)\\.cpp$")
foreach(name ${SX_CHANGED})
    list(REMOVE_ITEM SX_SRCS ${SX_SRC}/${name})
endforeach()

# Replaces text in a copy of an engine file, and stops when the text is not
# there: a change must not get lost without a word.
function(sx_change file old new)
    file(READ ${file} text)
    string(FIND "${text}" "${old}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "Not found in ${file}: ${old}")
    endif()
    string(REPLACE "${old}" "${new}" text "${text}")
    file(WRITE ${file} "${text}")
endfunction()

# Replaces all from `from` up to `to`, or up to the end when `to` is empty.
function(sx_cut file from to new)
    file(READ ${file} text)
    string(FIND "${text}" "${from}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "Not found in ${file}: ${from}")
    endif()
    string(SUBSTRING "${text}" 0 ${at} before)
    string(SUBSTRING "${text}" ${at} -1 text)
    set(end -1)
    if(NOT to STREQUAL "")
        string(FIND "${text}" "${to}" end)
        if(end EQUAL -1)
            message(FATAL_ERROR "Not found in ${file} after \"${from}\": ${to}")
        endif()
        string(SUBSTRING "${text}" ${end} -1 text)
    else()
        set(text "")
    endif()
    file(WRITE ${file} "${before}${new}${text}")
endfunction()

# sx_make_changed_sources(<folder>): sets SX_CHANGED_SRCS.
function(sx_make_changed_sources folder)
    file(MAKE_DIRECTORY ${folder}/new)
    set(new ${folder}/new)
    foreach(name ${SX_CHANGED})
        # CMake runs again when one of them changes.
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SX_SRC}/${name})
        execute_process(COMMAND ${CMAKE_COMMAND} -E copy ${SX_SRC}/${name} ${new}/${name})
    endforeach()

    # ---- supertux.cpp
    sx_change(${new}/supertux.cpp "int main(int argc" "int main_of_supertux(int argc")
    sx_change(${new}/supertux.cpp "#include \"leveleditor.h\"" "")
    sx_change(${new}/supertux.cpp "    leveleditor(level_startup_file);" "")

    # ---- setup.cpp
    # The files come from the pack (port/sx_engine.cpp has these three), and
    # the picture, the sound's start, the window's icon and the command line
    # are the port's.
    sx_cut(${new}/setup.cpp "int faccessible(const char *filename)" "/* Can we write to this location? */" "")
    sx_cut(${new}/setup.cpp "string_list_type dsubdirs(" "void free_strings(" "")
    sx_cut(${new}/setup.cpp "  char *home;" "  st_dir = (char *) malloc" [=[  const char *home = sxp_save_dir();
  char str[1024];
]=])
    sx_change(${new}/setup.cpp [=[strcat(st_dir, "/.supertux");]=] "")
    sx_cut(${new}/setup.cpp "  // User has not that a datadir" "/* Create and setup menus. */" "}

")
    sx_cut(${new}/setup.cpp "void st_video_setup(void)" "/* --- SHUTDOWN --- */" [=[void st_joystick_setup(void)
{
  use_joystick = false;
}

void st_audio_setup(void)
{
  if (open_audio(44100, AUDIO_S16, 2, 2048) < 0)
    audio_device = false;
}

]=])
    sx_change(${new}/setup.cpp "  SDL_Quit();" "")
    sx_change(${new}/setup.cpp "  st_shutdown();
  abort();" "  sx_fail(reason.c_str(), details.c_str());")
    sx_cut(${new}/setup.cpp "/* Set Icon (private) */" "" [=[void parseargs(int, char**)
{
  loadconfig();
  sx_settings_read();
}
]=])
    sx_change(${new}/setup.cpp "  seticon();" "")
    sx_change(${new}/setup.cpp "  SDL_EnableUNICODE(1);" "")
    sx_change(${new}/setup.cpp "/* Local function prototypes: */" "#include \"sx_platform.h\"
#include \"sound.h\"
void sx_settings_read();
/* Local function prototypes: */")
    # The menus
    sx_change(${new}/setup.cpp [=[  main_menu->additem(MN_ACTION,"Level Editor",0,0, MNID_LEVELEDITOR);]=] "")
    sx_change(${new}/setup.cpp [=[  options_menu->additem(MN_DEACTIVE,"OpenGL (not supported)",use_gl, 0, MNID_OPENGL);]=] "")
    sx_change(${new}/setup.cpp [=[MN_TOGGLE,"Fullscreen",use_fullscreen,0]=] [=[MN_TOGGLE,"Wide picture",sx_wide,0]=])
    sx_change(${new}/setup.cpp [=[      options_menu->get_item_by_id(MNID_OPENGL).toggled = false;]=] "")
    sx_cut(${new}/setup.cpp "      if(use_fullscreen != options_menu" "      break;
    case MNID_SOUND" [=[      if(sx_wide != (bool)options_menu->isToggled(MNID_FULLSCREEN))
        sx_set_wide(!sx_wide);
]=])

    # ---- configfile.cpp: two settings more
    sx_change(${new}/configfile.cpp [=[  reader.read_bool("fullscreen", &use_fullscreen);]=] [=[  reader.read_bool("wide",       &sx_wide);
  reader.read_int ("volume",     &sx_volume);
  sx_volume = sx_volume < 0 ? 0 : (sx_volume > 100 ? 100 : sx_volume);]=])
    sx_change(${new}/configfile.cpp [=[      fprintf(config, "\t(fullscreen %s)\n", use_fullscreen ? "#t" : "#f");]=] [=[      fprintf(config, "\t(wide       %s)\n", sx_wide ? "#t" : "#f");
      fprintf(config, "\t(volume     %d)\n", sx_volume);]=])
    # A file that is not whole: the settings of a first start.
    sx_change(${new}/configfile.cpp "  if (strcmp(lisp_symbol(lisp_car(root_obj)), \"supertux-config\") != 0)"
        "  if (root_obj->type != LISP_TYPE_CONS || strcmp(lisp_symbol(lisp_car(root_obj)), \"supertux-config\") != 0)")

    # ---- lispreader.cpp: no compressed files (shim/zlib.h is empty)
    sx_cut(${new}/lispreader.cpp "lisp_object_t* lisp_read_from_gzfile(const char* filename)" "bool has_suffix(" "lisp_object_t* lisp_read_from_gzfile(const char*)
{
  return 0;
}

")
    # A file that cannot be read is no file
    sx_change(${new}/lispreader.cpp "          fclose(in);
        }

      return obj;" "          fclose(in);
          if (obj == &error_object || obj == &end_marker || obj == &close_paren_marker || obj == &dot_marker)
            obj = 0;
        }

      return obj;")

    # ---- gameloop.cpp
    # A key at the end of a level is no gamepad's button.
    sx_change(${new}/gameloop.cpp "                  default:
                    break;
                  }
              }
          
" "                  default:
                    break;
                  }
              }
              break;
          
")
    sx_change(${new}/gameloop.cpp "#include \"defines.h\"" "#include \"defines.h\"
#include \"sx_engine.h\"")
    sx_change(${new}/gameloop.cpp "    get_level()->img_bkgd->draw(0, 0);" "    sx_draw_background(get_level()->img_bkgd, 0);")
    # The same place to start again, whatever the picture's width.
    sx_change(${new}/gameloop.cpp "if (i->x - screen->w/2 < old_x_pos" "if (i->x - 320 < old_x_pos")
    # Esc ends the pause too.
    sx_change(${new}/gameloop.cpp "  if(game_pause)
    return;" "  if(game_pause)
    {
      game_pause = false;
      st_pause_ticks_stop();
      return;
    }")
    sx_change(${new}/gameloop.cpp "GameSession::process_events()
{" "GameSession::process_events()
{
  sx_reader = SX_IN_LEVEL;")
    # The world moves in steps of 10 ms at most, as at the 100 pictures a
    # second that the engine was made for: with longer ones Tux jumps
    # differently, and falls through things. A picture that took very long
    # (an SD card, a menu) counts for 100 ms.
    sx_change(${new}/gameloop.cpp [=[          // Update the world
          check_end_conditions();
          if (end_sequence == ENDSEQUENCE_RUNNING)
             action(frame_ratio/2);
          else if(end_sequence == NO_ENDSEQUENCE)
             action(frame_ratio);]=] [=[          if (frame_ratio > 10)
            frame_ratio = 10;
          const int steps = frame_ratio > 1 ? (int)ceil(frame_ratio) : 1;
          World* const same = world;
          for (int step = 0; step < steps && exit_status == ES_NONE && world == same; ++step)
            {
              // Update the world
              check_end_conditions();
              if (world != same)
                break;
              if (end_sequence == ENDSEQUENCE_RUNNING)
                 action(frame_ratio/steps/2);
              else if(end_sequence == NO_ENDSEQUENCE)
                 action(frame_ratio/steps);
            }]=])
    sx_change(${new}/gameloop.cpp "          SDL_Delay(50);" "          if (game_pause)
            SDL_Delay(50);")
    # The status line goes to the sides of a wide picture.
    sx_change(${new}/gameloop.cpp "\"TIME'S UP\", 224," "\"TIME'S UP\", 224 + sx_extra()/2,")
    sx_change(${new}/gameloop.cpp "\"TIME\", 224," "\"TIME\", 224 + sx_extra()/2,")
    sx_change(${new}/gameloop.cpp "gold_text->draw(str, 304," "gold_text->draw(str, 304 + sx_extra()/2,")
    sx_change(${new}/gameloop.cpp "\"COINS\", screen->h," "\"COINS\", 480 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "gold_text->draw(str, 608," "gold_text->draw(str, 608 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "\"LIVES\", 480," "\"LIVES\", 480 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "draw_align(str, 617," "draw_align(str, 617 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "tux_life->draw(565" "tux_life->draw(sx_extra()+565")
    sx_change(${new}/gameloop.cpp "\"FPS\", screen->h," "\"FPS\", 480 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "gold_text->draw(str, screen->h + 60," "gold_text->draw(str, 540 + sx_extra(),")
    sx_change(${new}/gameloop.cpp "  return exit_status;" "  sx_reader = SX_IN_TEXT;
  return exit_status;")

    # ---- gameobjs.cpp
    # Below a brick that jumps the engine paints a piece of background, at
    # the wrong place. world.cpp leaves the brick out instead.
    sx_cut(${new}/gameobjs.cpp "      Level* plevel = World::current()->get_level();

      // FIXME: overdrawing hack" "      Tile::draw(base.x - scroll_x," "")

    # ---- world.cpp
    sx_change(${new}/world.cpp "#include \"globals.h\"" "#include \"globals.h\"
#include \"sx_engine.h\"")
    sx_change(${new}/world.cpp [=[      int s = (int)((float)scroll_x * ((float)level->bkgd_speed/100.0f)) % screen->w;
      level->img_bkgd->draw_part(s, 0,0,0,level->img_bkgd->w - s, level->img_bkgd->h);
      level->img_bkgd->draw_part(0, 0,screen->w - s ,0,s,level->img_bkgd->h);]=]
        [=[      sx_draw_background(level->img_bkgd, (int)((float)scroll_x * ((float)level->bkgd_speed/100.0f)));]=])
    # Only the columns that show, and that the level has.
    sx_change(${new}/world.cpp "      for (x = 0; x < 21; ++x)" "      for (x = 0; x < columns; ++x)")
    sx_change(${new}/world.cpp "  /* Draw the real background */" "  int columns = screen->w / 32 + 1;
  if (columns > level->width - (int)(scroll_x / 32))
    columns = level->width - (int)(scroll_x / 32);
  /* Draw the real background */")
    sx_change(${new}/world.cpp "          Tile::draw(32*x - fmodf(scroll_x, 32), y * 32,
                     level->ia_tiles" "          if (!bouncy_bricks.empty() && sx_brick_jumps(x + (int)(scroll_x / 32), y))
            continue;
          Tile::draw(32*x - fmodf(scroll_x, 32), y * 32,
                     level->ia_tiles")

    # ---- menu.cpp
    # The picture's own pace is enough (port/sx_screen.cpp).
    sx_change(${new}/menu.cpp "    SDL_Delay(25);" "")
    # In the middle of the picture, also after its size changed.
    sx_change(${new}/menu.cpp "  int menu_height = get_height();
  int menu_width  = get_width();
" "  pos_x = screen->w/2;
  int menu_height = get_height();
  int menu_width  = get_width();
  // A list that is longer than the picture is high moves with the choice.
  if (menu_height + 20 > screen->h)
    pos_y = screen->h/2 + menu_height/2 - 24*active_item - 12;
  else if (pos_y < menu_height/2 || pos_y + menu_height/2 > screen->h)
    pos_y = screen->h/2;
")
    sx_change(${new}/menu.cpp [=[      snprintf(tmp, 64, "%d", *item->int_p);]=] [=[      snprintf(tmp, 64, "%s", SDL_GetKeyName(*item->int_p));]=])

    # A key field takes a key after Return, not at once: the first press of
    # "down" made that the key for "left".
    sx_change(${new}/menu.cpp "/* Set ControlField a key */" "static MenuItem* waits_for_key = 0;

/* Set ControlField a key */")
    sx_change(${new}/menu.cpp "  switch(*item->int_p)
" "  if (waits_for_key == item)
  {
    item->change_input(\"Press a key\");
    return;
  }
  switch(*item->int_p)
")
    sx_change(${new}/menu.cpp "    if(item[active_item].kind == MN_CONTROLFIELD)
    {
      if(key == SDLK_ESCAPE)
      {
        Menu::pop_current();
        return;
      }
      *item[active_item].int_p = key;
      menuaction = MENU_ACTION_DOWN;
      return;
    }
" "    if(waits_for_key != 0)
    {
      if(key != SDLK_ESCAPE)
        *waits_for_key->int_p = key;
      waits_for_key = 0;
      return;
    }
")
    sx_change(${new}/menu.cpp "      mouse_cursor->set_state(MC_NORMAL);
    }
    break;
  default:
    break;
  }
" "      mouse_cursor->set_state(MC_NORMAL);
    }
    break;
  default:
    break;
  }
  if(menuaction == MENU_ACTION_HIT && item[active_item].kind == MN_CONTROLFIELD)
  {
    waits_for_key = waits_for_key == 0 ? &item[active_item] : 0;
    menuaction = MENU_ACTION_NONE;
  }
")

    # ---- mousecursor.cpp: only for a player who has a mouse
    sx_change(${new}/mousecursor.cpp "  int x,y,w,h;" "  if (!sx_mouse_shown())
    return;
  int x,y,w,h;")

    # ---- text.cpp
    # The picture's own pace is enough (port/sx_screen.cpp).
    sx_change(${new}/text.cpp "      SDL_Delay(10);" "")
    sx_change(${new}/text.cpp "#include \"globals.h\"" "#include \"globals.h\"
#include \"sx_engine.h\"")
    sx_change(${new}/text.cpp "  SDL_Surface *conv;" "")
    sx_cut(${new}/text.cpp "  conv = SDL_DisplayFormatAlpha(" "}

Text::~Text()" "  shadow_chars = new Surface(file, SX_SHADOW_ALPHA);
")
    sx_change(${new}/text.cpp "  int done;
  float scroll;" "  sx_reader = SX_IN_TEXT;
  int done;
  float scroll;")
    # The last line of a file may have no end of line; one from a PC has two.
    sx_change(${new}/text.cpp "          temp[strlen(temp)-1]='\\0';" "          temp[strcspn(temp, \"\\r\\n\")]='\\0';")

    # ---- title.cpp
    sx_change(${new}/title.cpp "#include \"globals.h\"" "#include \"globals.h\"
#include \"sx_engine.h\"")
    # Only the titles: to read both whole maps stopped the badge's menu for 4 s.
    sx_change(${new}/title.cpp "    WorldMapNS::WorldMap worldmap;
    worldmap.loadmap(worldmap_list.item[i]);
    contrib_menu->additem(MN_ACTION, worldmap.get_world_title(),0,0," "    contrib_menu->additem(MN_ACTION, sx_level_title(datadir + \"/levels/worldmaps/\" + worldmap_list.item[i], worldmap_list.item[i]),0,0,")
    # The coins that Tux takes behind the menu are not the player's.
    sx_change(${new}/title.cpp "      worldmap.loadgame(savegame.c_str());" "      player_status.reset();
      worldmap.loadgame(savegame.c_str());")
    sx_change(${new}/title.cpp "#include \"leveleditor.h\"" "")
    sx_change(${new}/title.cpp "                  leveleditor();" "")
    sx_change(${new}/title.cpp "logo->draw( 160, 30);" "logo->draw( 160 + sx_extra()/2, 30);")
    # A second music manager stopped the first one's music behind its back.
    sx_change(${new}/title.cpp "music_manager = new MusicManager();" "music_manager = ::music_manager;")
    sx_change(${new}/title.cpp [=[        Level level;
        level.load(subset.name, i+1);
        contrib_subset_menu->additem(MN_ACTION, level.name, 0,0,i+1);]=] [=[        char file[1024];
        snprintf(file, 1024, "%s/levels/%s/level%d.stl", datadir.c_str(), subset.name.c_str(), i+1);
        contrib_subset_menu->additem(MN_ACTION, sx_level_title(file, "Noname"), 0,0,i+1);]=])
    # 60 pictures a second, and not one in 25 ms more than it takes to draw.
    # The animations count the pictures.
    sx_change(${new}/title.cpp "      SDL_Delay(25);" "")
    sx_change(${new}/title.cpp "  global_frame_counter++;" "  static unsigned int counted;
  if (SDL_GetTicks() - counted >= 33)
    {
      counted = SDL_GetTicks();
      global_frame_counter++;
    }")
    # `event` may be from nowhere when nothing happened.
    sx_change(${new}/title.cpp "      SDL_Event event;
      while (SDL_PollEvent(&event))
        {
          if (Menu::current())" "      SDL_Event event;
      memset(&event, 0, sizeof(event));
      while (SDL_PollEvent(&event))
        {
          if (Menu::current())")

    # ---- worldmap.cpp
    sx_change(${new}/worldmap.cpp "#include \"globals.h\"" "#include \"globals.h\"
#include \"sx_engine.h\"")
    sx_change(${new}/worldmap.cpp "  input_direction = D_NONE;
}

Tux::~Tux()" "  input_direction = D_NONE;
  back_direction = D_NONE;
}

Tux::~Tux()")
    # The last level counts before the story and the credits, not after them.
    sx_change(${new}/worldmap.cpp "                    if (!level->extro_filename.empty())
                      { " "                    if (!level->extro_filename.empty())
                      {
                        if (!savegame_file.empty())
                          savegame(savegame_file);")
    # Without reading all the tiles of all the levels.
    sx_cut(${new}/worldmap.cpp "  /** get level's title */" "}

void
WorldMap::on_escape_press()" "  level->title = sx_level_title(datadir + \"/levels/\" + level->name, \"<no title>\");
")
    sx_change(${new}/worldmap.cpp "WorldMap::get_input()
{" "WorldMap::get_input()
{
  sx_reader = SX_IN_MAP;")
    sx_change(${new}/worldmap.cpp "                case SDLK_LCTRL:
                case SDLK_RETURN:" "                case SDLK_LCTRL:
                case SDLK_SPACE:
                case SDLK_RETURN:")
    sx_change(${new}/worldmap.cpp "WorldMap::display()
{" "WorldMap::display()
{
  sx_map = this;")
    # The place on the map is kept too, and not only the levels.
    sx_change(${new}/worldmap.cpp "      SDL_Delay(20);
    }" "    }
  if (!savegame_file.empty())
    savegame(savegame_file);
  sx_map = 0;")
    # A map that is smaller than the picture goes in its middle.
    sx_change(${new}/worldmap.cpp "          if (offset.x < screen->w - width*32) offset.x = screen->w - width*32;" "          if (offset.x < screen->w - width*32) offset.x = screen->w - width*32;
          if (width*32 < screen->w) offset.x = (screen->w - width*32)/2;")
    sx_change(${new}/worldmap.cpp "  for(int y = 0; y < height; ++y)
    for(int x = 0; x < width; ++x)
      {
        Tile* tile" "  for(int y = 0; y < height; ++y)
    for(int x = 0; x < width; ++x)
      {
        if (x*32 + offset.x <= -32 || x*32 + offset.x >= screen->w || y*32 + offset.y <= -32 || y*32 + offset.y >= screen->h)
          continue;
        Tile* tile")
    sx_change(${new}/worldmap.cpp "\"COINS\", 320-64," "\"COINS\", screen->w/2-64,")
    sx_change(${new}/worldmap.cpp "draw_align(str, 320+64," "draw_align(str, screen->w/2+64,")
    sx_change(${new}/worldmap.cpp "\"LIVES\", 480," "\"LIVES\", 480 + sx_extra(),")
    sx_change(${new}/worldmap.cpp "draw_align(str, 617," "draw_align(str, 617 + sx_extra(),")
    sx_change(${new}/worldmap.cpp "tux_life->draw(565" "tux_life->draw(sx_extra()+565")
    # In one piece, and with an end that tells that it is whole.
    sx_change(${new}/worldmap.cpp "  std::ofstream out(filename.c_str());" "  std::ostringstream out;")
    sx_change(${new}/worldmap.cpp "      << \" )\\n\\n;; EOF ;;\" << std::endl;" "      << \" )\\n\\n\";
  FILE* file = fopen(filename.c_str(), \"w\");
  if (file)
    {
      fputs(out.str().c_str(), file);
      fclose(file);
    }")
    sx_change(${new}/worldmap.cpp "  if (strcmp(lisp_symbol(lisp_car(cur)), \"supertux-savegame\") != 0)"
        "  if (savegame->type != LISP_TYPE_CONS || strcmp(lisp_symbol(lisp_car(cur)), \"supertux-savegame\") != 0)")

    # Only a real change touches the file that the compiler reads.
    set(made)
    foreach(name ${SX_CHANGED})
        execute_process(COMMAND ${CMAKE_COMMAND} -E copy_if_different ${new}/${name} ${folder}/${name})
        list(APPEND made ${folder}/${name})
    endforeach()
    set(SX_CHANGED_SRCS ${made} PARENT_SCOPE)
endfunction()

set(SX_PORT_SRCS
    ${SX_BASE}/port/sx_draw.c
    ${SX_BASE}/port/sx_files.c
    ${SX_BASE}/port/sx_image.c
    ${SX_BASE}/port/sx_mixer.c
    ${SX_BASE}/port/sx_script.c
    ${SX_BASE}/port/sx_sdl.c
    ${SX_BASE}/port/sx_stats.c
    ${SX_BASE}/port/sx_text.c
)
# These see the engine's headers and are built as engine files.
set(SX_ENGINE_PORT_SRCS
    ${SX_BASE}/port/sx_bot.cpp
    ${SX_BASE}/port/sx_engine.cpp
    ${SX_BASE}/port/sx_screen.cpp
    ${SX_BASE}/port/sx_texture.cpp
)
set(SX_VORBIS ${SX_BASE}/stb/stb_vorbis.c)

set(SX_INCS ${SX_BASE}/port ${SX_BASE}/shim ${SX_BASE}/stb)

# -UNDEBUG: tile.cpp reads a tile's number inside an assert().
# C++ of 2004. Some parts of the port look into its classes. picolibc and
# glibc both have a string.h that a folder of the engine must not hide.
set(SX_ENGINE_OPTIONS -w -std=gnu++98 -fpermissive -fno-access-control -fno-strict-aliasing -fsigned-char -UNDEBUG
    -DNOOPENGL -DPACKAGE="supertux" -DVERSION="0.1.3" -DDATA_PREFIX="data"
    -iquote ${SX_SRC} -include ${SX_BASE}/port/sx_prefix.h)
