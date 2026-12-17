#ifndef SERVER_LIST_H
#define SERVER_LIST_H

#include <thermite.h>

void ui_server_list_init(tenv* env);
void ui_server_list(tenv* env);
void ui_server_list_destroy(tenv* env);

// Forgets the card picked in the list (the IP was edited by hand).
void server_list_clear_selection(void);

#endif
