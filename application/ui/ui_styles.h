/**
 * @file ui_styles.h
 * @brief Contains information/function for the styles applied to UI elements that
 * can/needs to be reused across different modules.
 * 
 */
#ifndef _UI_STYLES_H_
#define _UI_STYLES_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "lvgl.h"

/**********     TYPEDEFS         **********/

/**********     DEFINES      **********/
#define UI_STYLES_FONT_TITLE          (&museo_moderno_black_24)
#define UI_STYLES_FONT_SECTION        (&lv_font_montserrat_18)
#define UI_STYLES_FONT_LABEL          (&lv_font_montserrat_20)
#define UI_STYLES_FONT_CTRL           (&lv_font_montserrat_20)
#define UI_STYLES_FONT_SMALL          (&lv_font_montserrat_16)

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * @brief
 */
void ui_style_msgbox(lv_obj_t* msgbox);
void ui_styles_slider(lv_obj_t* slider);


#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_UI_STYLES_H_
