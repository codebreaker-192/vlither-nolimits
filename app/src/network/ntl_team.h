#ifndef NTL_TEAM_H
#define NTL_TEAM_H

#include <stdbool.h>
#include <thermite.h>

#define NTL_TEAM_MAX 64
#define NTL_CHAT_MAX 32

typedef struct {
  char sender[64];
  char text[128];
  bool is_me;
} ntl_team_chat_msg;

typedef struct {
  char nick[64];
  char srv[64];
  char ver[16];
  char owner[32];
  char dt[96];
  char msg[96];
  float x;
  float y;
  int sid;
  int score;
  int rank;
} ntl_team_member;

void ntl_team_tick(tenv* env);
void ntl_team_disconnect(void);
void ntl_team_connect_now(tenv* env);
bool ntl_team_connected(void);
bool ntl_team_connecting(void);
int ntl_team_member_count(void);
int ntl_team_get_members(ntl_team_member* out, int max_count);
const char* ntl_team_status_text(void);
void ntl_team_send_chat(const char* text);
int ntl_team_get_chat(ntl_team_chat_msg* out, int max_count);
void ntl_team_clear_chat(void);

#endif
