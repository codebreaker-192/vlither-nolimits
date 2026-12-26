#ifndef SERVER_BOOTSTRAP_H
#define SERVER_BOOTSTRAP_H

#include <stdbool.h>
#include <stddef.h>

typedef struct bootstrap_server {
  int id;
  char ip[16];
  int port;
  int cluster;
  int ac;
  bool active;
} bootstrap_server;

int server_bootstrap_parse_envelope(const char* raw, size_t len,
                                    const char** out_ip_file,
                                    size_t* out_len);

int server_bootstrap_decode_ipfile(const char* s, size_t len,
                                   bootstrap_server* out, int max_out,
                                   bool only_active);

int server_bootstrap_parse(const char* raw, size_t len, bootstrap_server* out,
                           int max_out, bool only_active);

#endif
