#ifndef TENTRY_H
#define TENTRY_H

#include "tenv.h"

#define TDEF_USER_DATA(data) typedef struct tuser_data data tuser_data

int tentry(int argc, char** argv, size_t usr_size);

#ifdef VLITHER_GAMEACTIVITY
struct android_app;
void tentry_android(struct android_app* app, size_t usr_size);
void tentry_android_finish(void);

#define TDEF_ENTRY()\
  void android_main(struct android_app* app) {\
    tentry_android(app, sizeof(tuser_data));\
  }
#else
#define TDEF_ENTRY()\
  int main(int argc, char** argv) {\
    return tentry(argc, argv, sizeof(tuser_data));\
  }
#endif

#endif
