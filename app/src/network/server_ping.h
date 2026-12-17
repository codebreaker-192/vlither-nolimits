#ifndef SERVER_PING_H
#define SERVER_PING_H

#include <stdbool.h>

typedef enum ping_state {
  PING_PENDING = 0,
  PING_OK = 1,
  PING_DEAD = 2
} ping_state;

// One server of the list with the result of the two probe phases.
typedef struct pinged_server {
  int id;  // -1 is shown as N/A (BattleDome entries)
  const char* ip;
  bool dome;
  ping_state state;
  int ms;
  int port;
  const char* name;  // BattleDome region label, NULL for public servers
} pinged_server;

// Starts the first probe sweep. Safe to call every frame.
void server_ping_start(void);
// Persists the finished sweep so the next launch can reuse it.
void server_ping_update(void);
// Restarts the sweep. Ignored while a sweep is still running.
void server_ping_refresh(void);
bool server_ping_in_progress(void);
bool server_ping_from_cache(void);
// 0..1 over every server (public + BattleDome).
float server_ping_progress(void);
int server_ping_found(bool dome);
int server_ping_total(bool dome);
// Fills out with the entry state. Returns false only for an invalid index.
bool server_ping_get(bool dome, int index, pinged_server* out);

#endif
