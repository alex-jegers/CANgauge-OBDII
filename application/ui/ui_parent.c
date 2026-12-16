/**********     INCLUDES        **********/
#include "ui_parent.h"
#include "ui_helpers/ui_helpers.h"
/**********     TYPEDEFS         **********/

/**********		DEFINES		**********/

/**********		EXTERNAL VARIABLE DEFINITIONS		**********/

/**********		STATIC VARIABLES		**********/
static lv_obj_t* prv_parent_obj;

/**********		STATIC FUNCTION DECLRATIONS		**********/

/**********		STATIC FUNCTION DEFINITIONS		**********/

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
lv_obj_t* ui_parent_init()
{
	prv_parent_obj = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(prv_parent_obj, lv_color_hex(UI_COLOR_BLACK), LV_STATE_DEFAULT);
	lv_obj_set_layout(prv_parent_obj, LV_LAYOUT_FLEX);
	lv_obj_set_flex_flow(prv_parent_obj, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(prv_parent_obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY);
	//lv_obj_set_style_pad_top(prv_parent_obj, 70, LV_STATE_DEFAULT);
	//lv_obj_set_style_pad_bottom(prv_parent_obj, 70, LV_STATE_DEFAULT);
	lv_obj_set_scroll_snap_x(prv_parent_obj, LV_SCROLL_SNAP_CENTER);
	lv_obj_set_scroll_dir(prv_parent_obj, LV_DIR_HOR);
	lv_obj_set_scrollbar_mode(prv_parent_obj, LV_SCROLLBAR_MODE_OFF);
	return prv_parent_obj;
}

lv_obj_t* ui_parent_get_parent()
{
	return prv_parent_obj;
}

void ui_parent_load()
{
	lv_screen_load(prv_parent_obj);
}
