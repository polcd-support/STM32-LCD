/**
 ****************************************************************************************************
 * @file        pic.h
 * @brief       LOGO图片数据(260*238 RGB888, 前8字节为图片头)
 ****************************************************************************************************
 */

#ifndef __PIC_H
#define __PIC_H

#include "./SYSTEM/sys/sys.h"

#define LOGO_PIC_WIDTH      260
#define LOGO_PIC_HEIGHT     238

extern const uint8_t gImage_logo[];     /* 260*238 RGB888, 前8字节为图片头 */

#endif
