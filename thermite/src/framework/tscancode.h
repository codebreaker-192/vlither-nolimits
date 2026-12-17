// Guard name must not collide with the TSCANCODE_H key macro below.
#ifndef TSCANCODE_H_INCLUDED
#define TSCANCODE_H_INCLUDED

// Scancode values kept identical to the ones SDL used (USB HID usage table)
// so hotkeys already saved in user.dat keep working after dropping SDL.
#define TSCANCODE_A 4
#define TSCANCODE_B 5
#define TSCANCODE_C 6
#define TSCANCODE_D 7
#define TSCANCODE_E 8
#define TSCANCODE_F 9
#define TSCANCODE_G 10
#define TSCANCODE_H 11
#define TSCANCODE_I 12
#define TSCANCODE_J 13
#define TSCANCODE_K 14
#define TSCANCODE_L 15
#define TSCANCODE_M 16
#define TSCANCODE_N 17
#define TSCANCODE_O 18
#define TSCANCODE_P 19
#define TSCANCODE_Q 20
#define TSCANCODE_R 21
#define TSCANCODE_S 22
#define TSCANCODE_T 23
#define TSCANCODE_U 24
#define TSCANCODE_V 25
#define TSCANCODE_W 26
#define TSCANCODE_X 27
#define TSCANCODE_Y 28
#define TSCANCODE_Z 29
#define TSCANCODE_1 30
#define TSCANCODE_2 31
#define TSCANCODE_3 32
#define TSCANCODE_4 33
#define TSCANCODE_5 34
#define TSCANCODE_6 35
#define TSCANCODE_7 36
#define TSCANCODE_8 37
#define TSCANCODE_9 38
#define TSCANCODE_0 39
#define TSCANCODE_RETURN 40
#define TSCANCODE_ESCAPE 41
#define TSCANCODE_BACKSPACE 42
#define TSCANCODE_TAB 43
#define TSCANCODE_SPACE 44
#define TSCANCODE_F1 58
#define TSCANCODE_F2 59
#define TSCANCODE_F3 60
#define TSCANCODE_F4 61
#define TSCANCODE_F5 62
#define TSCANCODE_F6 63
#define TSCANCODE_F7 64
#define TSCANCODE_F8 65
#define TSCANCODE_F9 66
#define TSCANCODE_F10 67
#define TSCANCODE_F11 68
#define TSCANCODE_F12 69
#define TSCANCODE_RIGHT 79
#define TSCANCODE_LEFT 80
#define TSCANCODE_DOWN 81
#define TSCANCODE_UP 82
#define TSCANCODE_COUNT 512

static inline int tscancode_from_char(char c) {
  if (c >= 'a' && c <= 'z') return TSCANCODE_A + (c - 'a');
  if (c >= 'A' && c <= 'Z') return TSCANCODE_A + (c - 'A');
  if (c >= '1' && c <= '9') return TSCANCODE_1 + (c - '1');
  if (c == '0') return TSCANCODE_0;
  if (c == ' ') return TSCANCODE_SPACE;
  return -1;
}

static inline char tscancode_to_char(int sc) {
  if (sc >= TSCANCODE_A && sc <= TSCANCODE_Z) return (char)('A' + (sc - TSCANCODE_A));
  if (sc >= TSCANCODE_1 && sc <= TSCANCODE_9) return (char)('1' + (sc - TSCANCODE_1));
  if (sc == TSCANCODE_0) return '0';
  if (sc == TSCANCODE_SPACE) return ' ';
  return '?';
}

#endif
