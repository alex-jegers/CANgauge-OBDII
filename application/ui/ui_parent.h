/**
 * @file ui_parent.h
 * @brief The gauges checkbox screen, settings screen, and data logger screen
 * are all their own separate "modules" but exist on the top level LVGL object.
 * This file was created to manage that top level object rather than one of
 * those 3 child screens managing it.
 * 
 */
#ifndef _UI_PARENT_H_
#define _UI_PARENT_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "lvgl.h"
/**********     TYPEDEFS         **********/

/**********     DEFINES      **********/

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * @brief Creates an LVGL screen with flex flow row.
 */
lv_obj_t* ui_parent_init();
lv_obj_t* ui_parent_get_parent();
void ui_parent_load();


#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_UI_PARENT_H_
