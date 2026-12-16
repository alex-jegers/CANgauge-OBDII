/**********     INCLUDES        **********/
#include "ui_styles.h"
#include "ui_helpers/ui_helpers.h"
#include "ui_helpers/fonts/cg_fonts.h"

/**********     TYPEDEFS         **********/

/**********		DEFINES		**********/

/**********		EXTERNAL VARIABLE DEFINITIONS		**********/

/**********		STATIC VARIABLES		**********/

/**********		STATIC FUNCTION DECLRATIONS		**********/

/**********		STATIC FUNCTION DEFINITIONS		**********/

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
void ui_style_msgbox(lv_obj_t* msgbox)
{
	lv_obj_set_width(msgbox, 340);
	lv_obj_center(msgbox);
	lv_obj_set_style_bg_color(msgbox, lv_color_hex(UI_COLOR_DARK_GRAY), 0);
	lv_obj_set_style_bg_opa(msgbox, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(msgbox, 2, 0);
	lv_obj_set_style_border_color(msgbox, lv_color_hex(UI_COLOR_GRAY), 0);
	lv_obj_set_style_radius(msgbox, 28, 0);
	lv_obj_set_style_shadow_width(msgbox, 40, 0);
	lv_obj_set_style_shadow_color(msgbox, lv_color_hex(UI_COLOR_TRUE_BLACK), 0);
	lv_obj_set_style_shadow_opa(msgbox, LV_OPA_COVER, 0);
	lv_obj_set_style_text_color(msgbox, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_set_style_text_font(msgbox, UI_STYLES_FONT_LABEL, 0);
	lv_obj_set_style_pad_all(msgbox, 8, 0);

	lv_obj_t* content = lv_msgbox_get_content(msgbox);
	lv_obj_set_style_text_align(content, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_style_pad_all(content, 16, 0);

	lv_obj_t* footer = lv_msgbox_get_footer(msgbox);
	if (footer != NULL)
	{
		lv_obj_set_style_bg_opa(footer, LV_OPA_TRANSP, 0);
		lv_obj_set_style_border_width(footer, 0, 0);
		lv_obj_set_style_pad_all(footer, 10, 0);
		lv_obj_set_style_pad_column(footer, 10, 0);
		lv_obj_set_height(footer, LV_SIZE_CONTENT);
		uint32_t cnt = lv_obj_get_child_count(footer);
		for (uint32_t i = 0; i < cnt; i++)
		{
			lv_obj_t* b = lv_obj_get_child(footer, i);
			lv_obj_set_height(b, 52);
			lv_obj_set_style_radius(b, LV_RADIUS_CIRCLE, 0);
			lv_obj_set_style_shadow_width(b, 0, 0);
			lv_obj_set_style_text_color(b, lv_color_hex(UI_COLOR_WHITE), 0);
			lv_obj_set_style_text_font(b, UI_STYLES_FONT_LABEL, 0);
		}
		/* ui_helpers colors every footer button red; make "Close" the quiet one. */
		if (cnt > 1)
		{
			lv_obj_t* close_btn = lv_obj_get_child(footer, (int32_t)cnt - 1);
			lv_obj_set_style_bg_color(close_btn, lv_color_hex(UI_COLOR_BLACK), 0);
			lv_obj_set_style_border_color(close_btn, lv_color_hex(UI_COLOR_GRAY), 0);
			lv_obj_set_style_border_width(close_btn, 2, 0);
		}
	}
}
