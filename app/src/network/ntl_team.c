#include "ntl_team.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __ANDROID__
#include <jni.h>
#include <pthread.h>
extern JNIEnv* tandroid_jni_env(void);
extern void tandroid_jni_env_release(JNIEnv* env);
extern jobject tandroid_activity(void);
#endif

#include "../user.h"

#define NTL_TEAM_VER "9.79"
#define NTL_TEAM_POLL_SEC 1.0
#define NTL_TEAM_GRACE_SEC 15.0

#ifdef __ANDROID__
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_in_flight = false;
static bool g_connected = false;
static int g_members = 0;
static double g_last_ok_time = 0.0;
static ntl_team_member g_members_list[NTL_TEAM_MAX];
static char g_status[64] = "Disconnected";
static double g_next_poll = 0.0;
static char g_req_url[1024];
static char g_pending_msg[128];
static int g_pending_msg_polls = 0;
static char g_my_cid[16];
static char g_my_nick[64];
static ntl_team_chat_msg g_chat[NTL_CHAT_MAX];
static int g_chat_count = 0;
static struct {
  char nick[64];
  char msg[96];
} g_prev_msgs[NTL_TEAM_MAX];
static int g_prev_msg_count = 0;

static const char* chat_clean_nick(const char* nick) {
  size_t nlen = strlen(nick);
  if (nlen >= 8) {
    bool all_alnum = true;
    for (int k = 0; k < 8; k++) {
      unsigned char ch = (unsigned char)nick[k];
      if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9'))) {
        all_alnum = false;
        break;
      }
    }
    if (all_alnum) return nick + 8;
  }
  return nick;
}

static void chat_push_locked(const char* sender, const char* text, bool is_me) {
  if (!text || text[0] == '\0') return;
  if (g_chat_count >= NTL_CHAT_MAX) {
    memmove(&g_chat[0], &g_chat[1],
            (size_t)(NTL_CHAT_MAX - 1) * sizeof(ntl_team_chat_msg));
    g_chat_count = NTL_CHAT_MAX - 1;
  }
  ntl_team_chat_msg* cm = &g_chat[g_chat_count++];
  snprintf(cm->sender, sizeof(cm->sender), "%s", sender ? sender : "");
  snprintf(cm->text, sizeof(cm->text), "%s", text);
  cm->is_me = is_me;
}

static double mono_now(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void url_encode(char* out, size_t cap, const char* in) {
  static const char hex[] = "0123456789ABCDEF";
  size_t o = 0;
  if (!in) in = "";
  for (const unsigned char* p = (const unsigned char*)in; *p; p++) {
    unsigned char c = *p;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' ||
        c == '~') {
      if (o + 1 >= cap) break;
      out[o++] = (char)c;
    } else {
      if (o + 3 >= cap) break;
      out[o++] = '%';
      out[o++] = hex[(c >> 4) & 0xF];
      out[o++] = hex[c & 0xF];
    }
  }
  if (cap > 0) out[o] = '\0';
}

static void ensure_client_id(user_settings* us) {
  if (strlen(us->ntl_client_id) >= 8) return;
  static const char chars[] =
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
  for (int i = 0; i < 8; i++) {
    us->ntl_client_id[i] = chars[rand() % (int)(sizeof(chars) - 1)];
  }
  us->ntl_client_id[8] = '\0';
  save_user_settings(us);
}

static const char* find_obj_end(const char* p, const char* end) {
  int depth = 0;
  bool in_str = false;
  bool esc = false;
  for (; p < end; p++) {
    char c = *p;
    if (in_str) {
      if (esc) {
        esc = false;
      } else if (c == '\\') {
        esc = true;
      } else if (c == '"') {
        in_str = false;
      }
      continue;
    }
    if (c == '"') {
      in_str = true;
    } else if (c == '{') {
      depth++;
    } else if (c == '}') {
      depth--;
      if (depth == 0) return p;
    }
  }
  return NULL;
}

static void decode_html_entities(char* s) {
  if (!s) return;
  char* dst = s;
  const char* src = s;
  while (*src) {
    if (*src == '&') {
      if (strncmp(src, "&nbsp;", 6) == 0) {
        *dst++ = ' ';
        src += 6;
        continue;
      }
      if (strncmp(src, "&amp;", 5) == 0) {
        *dst++ = '&';
        src += 5;
        continue;
      }
      if (strncmp(src, "&lt;", 4) == 0) {
        *dst++ = '<';
        src += 4;
        continue;
      }
      if (strncmp(src, "&gt;", 4) == 0) {
        *dst++ = '>';
        src += 4;
        continue;
      }
      if (strncmp(src, "&quot;", 6) == 0) {
        *dst++ = '"';
        src += 6;
        continue;
      }
      if (strncmp(src, "&#39;", 5) == 0) {
        *dst++ = '\'';
        src += 5;
        continue;
      }
    }
    *dst++ = *src++;
  }
  *dst = '\0';
}

static bool json_str(const char* a, const char* b, const char* key, char* out,
                     size_t cap) {
  if (!out || cap == 0) return false;
  out[0] = '\0';
  char pat[48];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char* q = strstr(a, pat);
  if (!q || q >= b) return false;
  q = strchr(q, ':');
  if (!q || q >= b) return false;
  q++;
  while (q < b && isspace((unsigned char)*q)) q++;
  if (q >= b || *q != '"') return false;
  q++;
  size_t n = 0;
  while (q < b && *q != '"') {
    if (*q == '\\' && q + 1 < b) {
      q++;
      char c = *q++;
      if (c == 'u' && q + 4 <= b) {
        q += 4;
        continue;
      }
      if (c == 'n') c = ' ';
      else if (c == 'r') c = ' ';
      else if (c == 't') c = ' ';
      if (n + 1 < cap) out[n++] = c;
    } else {
      if (n + 1 < cap) out[n++] = *q;
      q++;
    }
  }
  out[n] = '\0';
  return true;
}

static double json_num(const char* a, const char* b, const char* key,
                       double fallback) {
  char pat[48];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char* q = strstr(a, pat);
  if (!q || q >= b) return fallback;
  q = strchr(q, ':');
  if (!q || q >= b) return fallback;
  q++;
  while (q < b && isspace((unsigned char)*q)) q++;
  if (q >= b) return fallback;
  bool quoted = (*q == '"');
  if (quoted) q++;
  char* endp = NULL;
  double v = strtod(q, &endp);
  if (endp == q) return fallback;
  return v;
}

static int parse_json_members(const char* body, size_t len,
                              ntl_team_member* out, int max_out) {
  int count = 0;
  const char* end = body + len;
  const char* p = body;
  while (count < max_out && (p = strchr(p, '{')) && p < end) {
    const char* e = find_obj_end(p, end);
    if (!e || e >= end) break;
    ntl_team_member* m = &out[count];
    memset(m, 0, sizeof(*m));
    m->sid = -1;
    if (json_str(p, e, "nick", m->nick, sizeof(m->nick))) {
      if (strncmp(m->nick, "00000000", 8) == 0) {
        p = e + 1;
        continue;
      }
      json_str(p, e, "srv", m->srv, sizeof(m->srv));
      json_str(p, e, "ver", m->ver, sizeof(m->ver));
      json_str(p, e, "owner", m->owner, sizeof(m->owner));
      json_str(p, e, "dt", m->dt, sizeof(m->dt));
      json_str(p, e, "msg", m->msg, sizeof(m->msg));
      decode_html_entities(m->msg);
      m->x = (float)json_num(p, e, "valx", 0.0);
      m->y = (float)json_num(p, e, "valy", 0.0);
      m->sid = (int)json_num(p, e, "sid", -1.0);
      m->score = (int)json_num(p, e, "score", 0.0);
      m->rank = (int)json_num(p, e, "rank", 0.0);
      count++;
    }
    p = e + 1;
  }
  return count;
}

static void* poll_worker(void* arg) {
  char* url_copy = (char*)arg;
  JNIEnv* jni = tandroid_jni_env();
  jobject activity = tandroid_activity();
  bool ok = false;
  int members = 0;
  ntl_team_member parsed[NTL_TEAM_MAX];

  if (jni && activity) {
    jclass cls = (*jni)->GetObjectClass(jni, activity);
    if (cls && !(*jni)->ExceptionCheck(jni)) {
      jmethodID method = (*jni)->GetMethodID(jni, cls, "fetchUrlBytes",
                                             "(Ljava/lang/String;)[B");
      if (method && !(*jni)->ExceptionCheck(jni)) {
        jstring jurl = (*jni)->NewStringUTF(jni, url_copy);
        if (jurl && !(*jni)->ExceptionCheck(jni)) {
          jbyteArray bytes =
              (jbyteArray)(*jni)->CallObjectMethod(jni, activity, method, jurl);
          if (!(*jni)->ExceptionCheck(jni) && bytes) {
            jsize len = (*jni)->GetArrayLength(jni, bytes);
            if (len > 0) {
              char* body = malloc((size_t)len + 1);
              if (body) {
                (*jni)->GetByteArrayRegion(jni, bytes, 0, len, (jbyte*)body);
                if (!(*jni)->ExceptionCheck(jni)) {
                  body[len] = '\0';
                  ok = true;
                  members = parse_json_members(body, (size_t)len, parsed,
                                               NTL_TEAM_MAX);
                }
                free(body);
              }
            }
            (*jni)->DeleteLocalRef(jni, bytes);
          }
          (*jni)->DeleteLocalRef(jni, jurl);
        }
      }
      (*jni)->DeleteLocalRef(jni, cls);
    }
    if ((*jni)->ExceptionCheck(jni)) (*jni)->ExceptionClear(jni);
  }
  if (jni) tandroid_jni_env_release(jni);
  free(url_copy);

  double now = mono_now();
  pthread_mutex_lock(&g_lock);
  g_in_flight = false;
  if (ok) {
    g_connected = true;
    g_last_ok_time = now;
    g_members = members;
    if (members > 0) {
      memcpy(g_members_list, parsed, (size_t)members * sizeof(ntl_team_member));
      size_t cid_len = strlen(g_my_cid);
      for (int i = 0; i < members; i++) {
        const ntl_team_member* m = &parsed[i];
        if (m->msg[0] == '\0') continue;
        if (cid_len >= 8 && strncmp(m->nick, g_my_cid, cid_len) == 0) continue;
        bool changed = true;
        for (int p = 0; p < g_prev_msg_count; p++) {
          if (strcmp(g_prev_msgs[p].nick, m->nick) == 0) {
            if (strcmp(g_prev_msgs[p].msg, m->msg) == 0) changed = false;
            break;
          }
        }
        if (changed) {
          chat_push_locked(chat_clean_nick(m->nick), m->msg, false);
        }
      }
      g_prev_msg_count = 0;
      for (int i = 0; i < members && g_prev_msg_count < NTL_TEAM_MAX; i++) {
        if (parsed[i].msg[0] == '\0') continue;
        snprintf(g_prev_msgs[g_prev_msg_count].nick,
                 sizeof(g_prev_msgs[0].nick), "%s", parsed[i].nick);
        snprintf(g_prev_msgs[g_prev_msg_count].msg, sizeof(g_prev_msgs[0].msg),
                 "%s", parsed[i].msg);
        g_prev_msg_count++;
      }
    }
    snprintf(g_status, sizeof(g_status), "Connected (%d members)", members);
  } else {
    if (g_last_ok_time > 0.0 && now - g_last_ok_time <= NTL_TEAM_GRACE_SEC) {
      g_connected = true;
    } else {
      g_connected = false;
      g_members = 0;
      snprintf(g_status, sizeof(g_status), "Connection failed");
    }
  }
  pthread_mutex_unlock(&g_lock);
  return NULL;
}

static void start_poll(tenv* env) {
  user_settings* us = &env->usr->usrs;
  game_data* g = &env->usr->gdata;
  ensure_client_id(us);

  char raw_nick[sizeof(us->ntl_client_id) + MAX_NICKNAME_LEN + 2];
  const char* vis = us->nickname[0] ? us->nickname : "";
  snprintf(raw_nick, sizeof(raw_nick), "%s%s", us->ntl_client_id, vis);

  bool in_game = g->conn == CONNECTED && g->curr_screen == PLAYING;
  float x = 0.0f;
  float y = 0.0f;
  int sid = -1;
  int acc = 0;
  if (in_game) {
    int n = tdarray_length(g->data.snakes);
    for (int i = n - 1; i >= 0; i--) {
      if (g->data.snakes[i].id == g->data.snake_id) {
        x = g->data.snakes[i].xx;
        y = g->data.snakes[i].yy;
        sid = g->data.snakes[i].ntl_id;
        acc = g->data.snakes[i].accessory;
        break;
      }
    }
  }

  const char* srv_raw = in_game ? us->ipv4 : "_GAME_MENU_";
  int max_ping = g->data.ping;
  for (int i = 0; i < PING_SAMPLE_COUNT; i++) {
    int p_ms = (int)(g->data.pings[i] + 0.5f);
    if (p_ms > max_ping) max_ping = p_ms;
  }
  double rate_km = 0.0;
  if (in_game && g->data.play_etm >= 30.0) {
    rate_km = ((double)g->data.score / (g->data.play_etm / 60.0)) / 1000.0;
  }
  char dt_raw[96];
  if (rate_km >= 0.05) {
    snprintf(dt_raw, sizeof(dt_raw), "FPS: %d @ %d(%d) ms @ %.1f K/m",
             g->data.fps, g->data.ping, max_ping, rate_km);
  } else {
    snprintf(dt_raw, sizeof(dt_raw), "FPS: %d @ %d(%d) ms @ 0 K/m",
             g->data.fps, g->data.ping, max_ping);
  }

  char msg_raw[128] = "";
  pthread_mutex_lock(&g_lock);
  snprintf(g_my_cid, sizeof(g_my_cid), "%s", us->ntl_client_id);
  snprintf(g_my_nick, sizeof(g_my_nick), "%s", vis);
  if (g_pending_msg[0] != '\0' && g_pending_msg_polls > 0) {
    snprintf(msg_raw, sizeof(msg_raw), "%s", g_pending_msg);
    g_pending_msg_polls--;
    if (g_pending_msg_polls <= 0) {
      g_pending_msg[0] = '\0';
    }
  }
  pthread_mutex_unlock(&g_lock);

  char enc_nick[192], enc_srv[128], enc_dt[192], enc_tid[192], enc_auth[192],
      enc_msg[384];
  url_encode(enc_nick, sizeof(enc_nick), raw_nick);
  url_encode(enc_srv, sizeof(enc_srv), srv_raw);
  url_encode(enc_dt, sizeof(enc_dt), dt_raw);
  url_encode(enc_tid, sizeof(enc_tid), us->ntl_team_id);
  url_encode(enc_auth, sizeof(enc_auth), us->ntl_auth_key);
  url_encode(enc_msg, sizeof(enc_msg), msg_raw);

  int n = snprintf(
      g_req_url, sizeof(g_req_url),
      "https://ntl-slither.com/slither/ntlplay-mt.php?auth=%s&tid=%s&nick=%s"
      "&score=%d&valx=%.0f&valy=%.0f&bot=false&sos=false&food=false&srv=%s"
      "&sid=%d&msg=%s&rank=%d&an=false&dt=%s&cs=%d&tg=%d&ver=" NTL_TEAM_VER
      "&tlm=&di=1000",
      enc_auth, enc_tid, enc_nick, in_game ? g->data.score : 0, x, y, enc_srv,
      sid, enc_msg, in_game ? g->data.rank : 0, enc_dt, acc, -1);
  if (n <= 0 || (size_t)n >= sizeof(g_req_url)) return;

  char* arg = strdup(g_req_url);
  if (!arg) return;

  pthread_mutex_lock(&g_lock);
  g_in_flight = true;
  if (!g_connected) snprintf(g_status, sizeof(g_status), "Connecting...");
  pthread_mutex_unlock(&g_lock);

  pthread_t th;
  if (pthread_create(&th, NULL, poll_worker, arg) == 0) {
    pthread_detach(th);
  } else {
    free(arg);
    pthread_mutex_lock(&g_lock);
    g_in_flight = false;
    snprintf(g_status, sizeof(g_status), "Error");
    pthread_mutex_unlock(&g_lock);
  }
}

void ntl_team_tick(tenv* env) {
  user_settings* us = &env->usr->usrs;
  if (!us->ntl_team_enabled || us->ntl_team_id[0] == '\0' ||
      us->ntl_auth_key[0] == '\0') {
    return;
  }
  double now = mono_now();
  pthread_mutex_lock(&g_lock);
  bool busy = g_in_flight;
  bool ready = now >= g_next_poll;
  if (!busy && ready) g_next_poll = now + NTL_TEAM_POLL_SEC;
  pthread_mutex_unlock(&g_lock);
  if (busy || !ready) return;
  start_poll(env);
}

void ntl_team_disconnect(void) {
  pthread_mutex_lock(&g_lock);
  g_connected = false;
  g_members = 0;
  g_last_ok_time = 0.0;
  g_next_poll = 0.0;
  g_pending_msg[0] = '\0';
  g_pending_msg_polls = 0;
  g_chat_count = 0;
  g_prev_msg_count = 0;
  snprintf(g_status, sizeof(g_status), "Disconnected");
  pthread_mutex_unlock(&g_lock);
}

void ntl_team_connect_now(tenv* env) {
  pthread_mutex_lock(&g_lock);
  g_next_poll = 0.0;
  pthread_mutex_unlock(&g_lock);
  ntl_team_tick(env);
}

bool ntl_team_connected(void) {
  pthread_mutex_lock(&g_lock);
  bool v = g_connected;
  pthread_mutex_unlock(&g_lock);
  return v;
}

bool ntl_team_connecting(void) {
  pthread_mutex_lock(&g_lock);
  bool v = g_in_flight;
  pthread_mutex_unlock(&g_lock);
  return v;
}

int ntl_team_member_count(void) {
  pthread_mutex_lock(&g_lock);
  int v = g_members;
  pthread_mutex_unlock(&g_lock);
  return v;
}

int ntl_team_get_members(ntl_team_member* out, int max_count) {
  if (!out || max_count <= 0) return 0;
  pthread_mutex_lock(&g_lock);
  int n = g_members;
  if (n > max_count) n = max_count;
  if (n > 0) memcpy(out, g_members_list, (size_t)n * sizeof(ntl_team_member));
  pthread_mutex_unlock(&g_lock);
  return n;
}

const char* ntl_team_status_text(void) {
  static char buf[64];
  pthread_mutex_lock(&g_lock);
  memcpy(buf, g_status, sizeof(buf));
  pthread_mutex_unlock(&g_lock);
  return buf;
}

void ntl_team_send_chat(const char* text) {
  if (!text) return;
  while (*text == ' ' || *text == '\t') text++;
  if (text[0] == '\0') return;
  pthread_mutex_lock(&g_lock);
  snprintf(g_pending_msg, sizeof(g_pending_msg), "%s", text);
  g_pending_msg_polls = 5;
  chat_push_locked(g_my_nick, text, true);
  g_next_poll = 0.0;
  pthread_mutex_unlock(&g_lock);
}

int ntl_team_get_chat(ntl_team_chat_msg* out, int max_count) {
  if (!out || max_count <= 0) return 0;
  pthread_mutex_lock(&g_lock);
  int n = g_chat_count;
  if (n > max_count) n = max_count;
  if (n > 0) {
    int start = g_chat_count - n;
    memcpy(out, &g_chat[start], (size_t)n * sizeof(ntl_team_chat_msg));
  }
  pthread_mutex_unlock(&g_lock);
  return n;
}

void ntl_team_clear_chat(void) {
  pthread_mutex_lock(&g_lock);
  g_chat_count = 0;
  pthread_mutex_unlock(&g_lock);
}
#else
void ntl_team_tick(tenv* env) { (void)env; }
void ntl_team_disconnect(void) {}
void ntl_team_connect_now(tenv* env) { (void)env; }
bool ntl_team_connected(void) { return false; }
bool ntl_team_connecting(void) { return false; }
int ntl_team_member_count(void) { return 0; }
int ntl_team_get_members(ntl_team_member* out, int max_count) {
  (void)out;
  (void)max_count;
  return 0;
}
const char* ntl_team_status_text(void) { return "Disconnected"; }
void ntl_team_send_chat(const char* text) { (void)text; }
int ntl_team_get_chat(ntl_team_chat_msg* out, int max_count) {
  (void)out;
  (void)max_count;
  return 0;
}
void ntl_team_clear_chat(void) {}
#endif
