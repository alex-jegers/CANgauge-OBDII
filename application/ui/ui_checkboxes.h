
#ifndef _UI_CHECKBOXES_H_
#define _UI_CHECKBOXES_H_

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
void ui_checkboxes_load();
void ui_checkboxes_init(lv_obj_t* parent);
void ui_checkboxes_delete();		//Delete all the ui elements.

void ui_checkboxes_create_cb(const char* name);
void ui_delete_gauge_select_checkboxes();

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

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_UI_CHECKBOXES_H_
