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
typedef enum
{
	UI_GAUGES_INDICATOR_NEEDLE,
	UI_GAUGES_INDICATOR_ARC,
}ui_gauges_indicator_t;

#define PRV_FONT_NAME_STRLEN			30		//Technically the max file name length is 255 but really are we gonna have a font name longer than 30 chars??
typedef struct ui_gauges_style_struct
{
	const lv_font_t* data_font;			//Font of the number showing the data.
	uint8_t data_font_size;				//Size in px.
	char data_font_name[PRV_FONT_NAME_STRLEN];

	const lv_font_t* desc_font;			//Font of the label describing the data (i.e. coolant temp).
	uint8_t desc_font_size;
	char desc_font_name[PRV_FONT_NAME_STRLEN];

	const lv_font_t* tick_font;			//Font of the small numbers next to the gauge tick marks.
	uint8_t tick_font_size;
	char tick_font_name[PRV_FONT_NAME_STRLEN];

	uint32_t bg_color;				//Color hex code of the background.
	uint32_t indicator_color;			//Color hex code of the needle or the arc, depending on which type of indicator is selected.
	uint32_t divider_color;				//Color hex code of the divider line that goes between gauge sections.
	uint32_t data_lbl_color;			//Color hex code of the data label.
	uint32_t desc_lbl_color;			//Color hex code of the description label.
	uint32_t tick_color;				//Color hex code of the tick marks and their label.
	ui_gauges_indicator_t indicator;	//The type of indicator, an arc or needle.
	uint16_t needle_start;				//Where the needle starts relative to the center of the screen.
	uint16_t needle_end;				//Where the needle ends relative to the center of the screen (must be greater than start).
	uint16_t indicator_width;			//The width of the indicator or arc.
}ui_gauges_style_t;
/**********     DEFINES      **********/

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * @brief Initializes the gauge screen and bind the gauge style. The struct
 * passed to style has to remain static.
 * @param style Describes the appearance of the gauge face. Has to remain
 * static, if NULL the default appearance will be used.
 */
void ui_gauges_init(ui_gauges_style_t* style);
void ui_gauges_clean();
ui_gauges_style_t* ui_gauges_get_style();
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
