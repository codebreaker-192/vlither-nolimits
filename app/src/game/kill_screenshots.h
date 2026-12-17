#ifndef KILL_SCREENSHOTS_H
#define KILL_SCREENSHOTS_H

typedef struct tenv tenv;

// Android only. Requests the legacy storage permission on old Android
// versions; modern versions use MediaStore and need no prompt.
void kill_photos_request_permission(void);

// Called after the game and ImGui have been rendered: records a copy of the
// clean game image (no HUD, so nothing flickers on screen).
void kill_photos_capture_ui(tenv* env);

// Called after the frame is submitted: submits the copy with its own fence.
void kill_photos_submit(tenv* env);

// Called every frame: picks up the finished PNG and hands it to Java.
void kill_photos_finish(tenv* env);

// Releases the capture resources. Call before tcontext_destroy.
void kill_photos_destroy(tenv* env);

#endif
