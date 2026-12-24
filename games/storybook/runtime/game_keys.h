/* Storybook (Bayonetta Origins: Cereza and the Lost Demon) default keyboard + mouse layout:
 * Both Cereza (left stick + L/ZL) and Cheshire (right stick + R/ZR) are playable simultaneously on keyboard alone
 * (WASD + IJKL) or with keyboard + mouse (WASD + mouse buttons, plus optional mouse right stick).
 *   Cereza:   LSTICK = W/A/S/D (walk: LCTRL), L (Hug / Interact) = Q, ZL (Witch Pulse / Thorn Bind) = LSHIFT or E, L3 = C
 *   Cheshire: RSTICK = I/J/K/L, ZR (Attack) = MOUSE1 or O, R (Elemental Skill) = MOUSE2 or U, R3 = MOUSE3 or H
 *   Face:     A (Confirm) = SPACE or ENTER, B (Cancel / Back) = BACKSPACE or V, X = R or MOUSE4, Y = F or MOUSE5
 *   D-pad:    Arrows or 1 / 2 / 3 / 4 (Elemental Cores / items / menus)
 *   System:   PLUS (Pause) = ESC, MINUS (Storybook / Map) = TAB */
#define GAME_KB_KEYS { \
    KB2(VK_SPACE, VK_RETURN), KB2(VK_BACK, 'V'), KB2('R', VK_XBUTTON1), KB2('F', VK_XBUTTON2), \
    'C', KB2(VK_MBUTTON, 'H'), 'Q', KB2(VK_RBUTTON, 'U'), KB2(VK_LSHIFT, 'E'), KB2(VK_LBUTTON, 'O'), \
    VK_ESCAPE, VK_TAB, KB2(VK_LEFT, '1'), KB2(VK_UP, '2'), KB2(VK_RIGHT, '3'), KB2(VK_DOWN, '4'), \
    'A', 'W', 'D', 'S', 'J', 'I', 'L', 'K', VK_LCONTROL \
}

/* controllers.ini from the keys on, as it is written on the first start, up to the mouse_camera line (affogato/runtime/nnpad_sdl.c default_ini) */
#define GAME_KB_TEXT \
"; Two keys for one button: separated by a comma (A = SPACE, ENTER). Pad and keyboard work at the same time (no switch needed).\r\n" \
"; Bayonetta Origins (Storybook) defaults: Cereza on left hand (WASD + Q/LShift/E), Cheshire on right hand (IJKL + O/U/H or Mouse).\r\n" \
"; Left stick (move Cereza; menus too). WALK held = 0.4 of the travel (slow walk).\r\n" \
"LSTICK_LEFT = A\r\nLSTICK_UP = W\r\nLSTICK_RIGHT = D\r\nLSTICK_DOWN = S\r\nWALK = LCTRL\r\n" \
"; Cereza: Hug Mode / Interact (L), Witch Pulse / Thorn Bind (ZL), L3 (STICK_L)\r\n" \
"L = Q\r\n" \
"ZL = LSHIFT, E\r\n" \
"STICK_L = C\r\n" \
"; Right stick (move Cheshire) from keys; enable mouse_camera below to also steer with the mouse\r\n" \
"RSTICK_LEFT = J\r\nRSTICK_UP = I\r\nRSTICK_RIGHT = L\r\nRSTICK_DOWN = K\r\n" \
"; Cheshire: Attack (ZR), Elemental Skill (R), R3 (STICK_R)\r\n" \
"ZR = MOUSE1, O\r\n" \
"R = MOUSE2, U\r\n" \
"STICK_R = MOUSE3, H\r\n" \
"; Face buttons: A confirm/action, B cancel/back, X action/map, Y action/recall\r\n" \
"A = SPACE, ENTER\r\n" \
"B = BACKSPACE, V\r\n" \
"X = R, MOUSE4\r\n" \
"Y = F, MOUSE5\r\n" \
"; System: Pause (PLUS) and Storybook / Map (MINUS)\r\n" \
"PLUS = ESC\r\n" \
"MINUS = TAB\r\n" \
"; D-pad: Elemental Cores, items and menus\r\n" \
"LEFT = LEFT, 1\r\nUP = UP, 2\r\nRIGHT = RIGHT, 3\r\nDOWN = DOWN, 4\r\n" \
"; Optional mouse right stick: when on, clicking into the game captures the cursor and mouse movement drives the right stick.\r\n" \
"; mouse_sensitivity: 1.0 = full stick at 1200 counts a second; mouse_invert_y = on: mouse up = right stick down.\r\n"
