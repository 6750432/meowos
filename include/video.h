#ifndef MEOW_VIDEO_H
#define MEOW_VIDEO_H

#include "types.h"

int video_init(void);
u32 video_framebuffer(void);
u32 video_width(void);
u32 video_height(void);
u32 video_pitch(void);
void video_test(void);
int video_play_fw_cfg(void);
int video_netplay(void);

#endif
