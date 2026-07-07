
#ifndef LIB_LPEG_H
#define LIB_LPEG_H

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/***        include files                                                   ***/
/******************************************************************************/

#include "epd_driver.h"

#include <stdint.h>

/******************************************************************************/
/***        macro definitions                                               ***/
/******************************************************************************/

/**
 * @brief Adds dithering to image rendering (Makes grayscale smoother on transitions)
 */
#define JPG_DITHERING 0

/**
 * @brief Measure the time consumed by jpeg image processing.
 */
#define LIBJPEG_MEASURE 1

/******************************************************************************/
/***        type definitions                                                ***/
/******************************************************************************/

/******************************************************************************/
/***        exported variables                                              ***/
/******************************************************************************/

/******************************************************************************/
/***        exported functions                                              ***/
/******************************************************************************/

void libjpeg_init(void);

/**
 * @brief EPD refresh mode selection.
 */
typedef enum {
    REFRESH_FULL   = 0,  /**< Full clear (4 cycles, ~32 pushes). Best quality, most flicker. */
    REFRESH_FAST   = 1,  /**< Fast partial (2 pushes, no epd_clear_area). Low flicker, slight ghosting acceptable. */
    REFRESH_MEDIUM = 2,  /**< Medium (1 clear cycle + draw). Balanced quality and speed. */
} RefreshMode_t;

/**
 * @brief Display JPEG image from buffer using the specified refresh mode.
 *
 * @param buff       Pointer to JPEG data buffer.
 * @param buff_size  Size of the buffer in bytes.
 * @param area       Target display area (x, y, width, height).
 * @param mode       Refresh mode: REFRESH_FULL / REFRESH_FAST / REFRESH_MEDIUM.
 */
void show_jpg_from_buff(uint8_t *buff, uint32_t buff_size, Rect_t area, RefreshMode_t mode);

// void show_jpg_from_spiffs(const char *fn);
void libjpeg_deinit(void);

#ifdef __cplusplus
}
#endif

#endif
/******************************************************************************/
/***        END OF FILE                                                     ***/
/******************************************************************************/