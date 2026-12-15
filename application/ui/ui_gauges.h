/**
 * @file template.h
 * @brief 
 * @date yyyy-mm-dd
 * 
 */
#ifndef _UI_GAUGES_H_
#define _UI_GAUGES_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "lvgl.h"
#include <stdint.h>

/**********     TYPEDEFS         **********/

/**********     DEFINES      **********/

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * @brief
 */

void ui_gauges_init();
void ui_gauges_set_gauge_value(float val, uint8_t idx);
void ui_gauges_create_gauge(const char* name, const char* units, int32_t min, int32_t max, uint8_t gauge_idx);
void ui_gauges_set_number_of_gauges(uint8_t num_gauges);
void ui_load_gauge_screen();

void ui_gauges_set_gauge_single_clicked_cb(void (*func)(lv_event_t* e));				//When the gauge screen itself is pressed.
void ui_gauges_set_gauge_long_pressed_cb(void (*func)(lv_event_t* e));
					//When the main screen is loaded.



#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_UI_GAUGES_H_
