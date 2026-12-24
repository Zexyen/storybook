/* Storybook's identity and settings: what the shared runtime, launcher and build tool (affogato/) know of this game. The
 * names are read by C, C++, resources, CMake and agbuild's build.rs, which takes the lines `#define PROJECT_X "..."` as they
 * are. affogato/runtime/game_options.h explains every GAME_* setting and has its default. */
#ifndef PROJECT_H
#define PROJECT_H
#define PROJECT_NAME "Storybook"         /* as the player sees it: window titles, messages, shortcuts */
#define PROJECT_SLUG "storybook"         /* the programs' names (<slug>-launcher, <slug>-game), window and desktop ids */
#define PROJECT_ENV "SB"                 /* the players' variables: SB_X is read as AG_X */
#define PROJECT_REPO "Zexyen/storybook"  /* the launcher updates from its releases */

#define LAUNCHER_FONTS {"Marcellus-Regular.ttf", "Marcellus", 400}     /* launcher/ui/fonts */

#define GAME_LANGUAGES(X) \
    X("en-US", "English") X("ja", "Japanese") X("fr", "French") X("de", "German") X("it", "Italian") X("es", "Spanish") \
    X("zh-Hans", "Chinese (Simp.)") X("zh-Hant", "Chinese (Trad.)") X("ko", "Korean") X("ru", "Russian")

#define GAME_COMMANDS storybook_command  /* --pkz-dump (pkz_dump.c) */

#define GAME_NATIVE_H_DOCKED 900
#define GAME_NATIVE_H_HANDHELD 720
#define GAME_HAS_ASPECT 1                /* the window texture takes the shape (game_shim_eh.c) */
#define GAME_ASPECT_TALLER 1             /* 16:10 is 1600x1000: the game has 16:9 views of a fixed size */
#define GAME_HAS_HUD_AREA 1              /* game_2d.h moves the corners */
#define GAME_HAS_SURROUND 1
#define GAME_HAS_SWAP_CONFIRM 0          /* the game's own prompts cannot follow it (#17) */
#define GAME_HAS_RAY_TRACING 0
#define GAME_HAS_CAMERA 0                /* the right stick is Cheshire: nothing for the invert camera rows to turn */
#define GAME_MOUSE_CAMERA_DEFAULT "off"

#define GAME_GFX_PRESETS(X) \
    X("resolution_scale", "0.5", "1.0", "1.6", "2.4") \
    X("hud_upscale",      "off", "off", "2x",  "4x") \
    X("deband",           "off", "on",  "on",  "on")

/* The rows that say more in this game's words (p: kb_ or pad_, the buttons' rows of the keyboard and of a controller). */
#define SB_BUTTON_ROWS(X, p) \
    X(p "l",     "Cereza: Hug / Interact (L)", "") X(p "zl",    "Cereza: Witch Pulse (ZL)", "") X(p "l3", "Cereza: Stick Press (L3)", "") \
    X(p "r",     "Cheshire: Skill (R)", "")        X(p "zr",    "Cheshire: Attack (ZR)", "")    X(p "r3", "Cheshire: Stick Press (R3)", "") \
    X(p "a",     "Confirm / A", "")                X(p "b",     "Cancel / B", "") \
    X(p "x",     "Action / X", "")                 X(p "y",     "Action / Y", "") \
    X(p "plus",  "Pause (Plus)", "")               X(p "minus", "Storybook / Map (Minus)", "")
#define GAME_ROW_TEXTS(X) \
    SB_BUTTON_ROWS(X, "kb_") SB_BUTTON_ROWS(X, "pad_") \
    X("kb_ls_up",   "Cereza: Move Up (LS)", "")   X("kb_ls_down",  "Cereza: Move Down (LS)", "") \
    X("kb_ls_left", "Cereza: Move Left (LS)", "") X("kb_ls_right", "Cereza: Move Right (LS)", "") X("kb_walk", "Cereza: Walk (Slow)", "") \
    X("kb_rs_up",   "Cheshire: Move Up (RS)", "")   X("kb_rs_down",  "Cheshire: Move Down (RS)", "") \
    X("kb_rs_left", "Cheshire: Move Left (RS)", "") X("kb_rs_right", "Cheshire: Move Right (RS)", "") \
    X("deadzone", "", "How far a stick moves before the game sees it, both sticks. Raise it if Cereza or Cheshire moves on its own.") \
    X("mouse_camera", "Mouse right stick", "Steer Cheshire (right stick) with the mouse in addition to keys. Captures the cursor when clicking the game window.") \
    X("mouse_sensitivity", "", "How fast mouse movement deflects the right stick when Mouse right stick is on.") \
    X("mouse_invert_y", "", "Flip vertical mouse movement for the right stick.")
#endif
