
#ifndef _UI_GAUGES_H_
#define _UI_GAUGES_H_

#include "lvgl.h"
#include "ui_helpers/ui_helpers.h"

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/

/**********     DEFINES      **********/
LV_IMAGE_DECLARE(cangauge_logo_header);

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
void ui_gauges_load();
void ui_gauges_init(lv_obj_t* parent);
void ui_gauges_delete();		//Delete all the ui elements.
/**
* ui_gauge_set_gauge_value
* params:
* val:
*/
void ui_gauges_set_gauge_value(float val, uint8_t idx);
void ui_gauges_create_gauge_checkbox(const char* name);
void ui_gauges_create_gauge(const char* name, const char* units, int32_t min, int32_t max, uint8_t gauge_idx);
void ui_gauges_set_number_of_gauges(uint8_t num_gauges);
void ui_load_gauge_screen();
void ui_delete_gauge_select_checkboxes();




/**
 * Callbacks for UI element events.
 */
void ui_gauges_set_gauge_single_clicked_cb(void (*func)(lv_event_t* e));				//When the gauge screen itself is pressed.
void ui_gauges_set_gauge_long_pressed_cb(void (*func)(lv_event_t* e));
void ui_gauges_set_scr_load_cb(lv_event_cb_t func);						//When the main screen is loaded.

/**
* @brief Sets the function callback for the view button being clicked or a checkbox
* being long pressed. This does not utilize a list for the checkbox long press so 
* only 1 function pointer can be assigned. Calling a second time with a different
* function will overwrite the first.
* 
* @attention An array of lv_obj[4] pointers is passed in the event user data, these are
* the checkboxes that are checked.
* 
* @param func A pointer to the function to call on the event.
*/
void ui_gauges_set_view_btn_cb(lv_event_cb_t func);
void ui_add_refresh_btn_event_cb(lv_event_cb_t func);					//Refresh the CAN connection.

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_TEMPLATE_H_
