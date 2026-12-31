/**********     INCLUDES        **********/
#include "ui_helpers/fonts/cg_fonts.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "ui_checkboxes.h"

/**********		DEFINES		**********/

/**********		EXTERNAL VARIABLE DEFINITIONS		**********/

/**********		STATIC VARIABLES		**********/
static bool prv_is_init = false;
static lv_obj_t* prv_gauge_select_checkboxes[4];	//Holds pointers to the gauge select checkboxes that are checked.
static uint8_t prv_selected_checkboxes_count = 0;		//Tracks how many checkboxes are currently checked.


/* UI Objects. */
static lv_obj_t* prv_main_scr;						//The parent object.
static lv_obj_t* prv_gauge_select_btn_container;	//The container that holds the checkboxes.
static lv_obj_t* prv_view_btn;						//The view button.
static lv_obj_t* prv_clear_btn;						//The clear button. 
static lv_obj_t* prv_logo_container;				//The logo, fixed at the top center.
static lv_font_t* prv_museo_moderno_reg_16;			//Font for "OBDII"

/* Internal Event Handlers */
static void prv_gauge_select_checkbox_handler(lv_event_t* e);
static void prv_curve_list_handler(lv_event_t* e);

/* External Event Handlers */
static lv_event_cb_t prv_view_gauges_event_cb = NULL;

/**********		STATIC FUNCTION DECLRATIONS		**********/
static void prv_deactivate_all_checkboxes();				//Removes the checkable flag from all the checkboxes in the parent container.
static void prv_activate_all_checkboxes();
static void prv_clear_all_checkboxes();						//Clears the checked state of all boxes, activates them, and nullifys the checkboxes array.
static uint8_t prv_add_checked_checkbox(lv_obj_t* cb);		//Adds a checkbox to the checkboxes array, returns the number of checkboxes in the array.
static uint8_t prv_remove_checked_checkbox(lv_obj_t* cb);	//Removes a checkbox from the list of checked checkboxes, returns the number of boxes in the array.


/**********		STATIC FUNCTION DEFINITIONS		**********/
/* Shifts each item in the list sideways so its left edge follows the round screen. */
static void prv_curve_list_handler(lv_event_t* e)
{
	/**
	 * These define the constants of the equation of a circle for the checkboxes to follow
	 * where (x-a)^2 + (y-b)^2 = r^2.
	 */
	const float a = 360.0, b = 240.0, r = 320.0;

	lv_obj_t* list = lv_event_get_current_target_obj(e);
	const int32_t screen_radius = 240;

	for (uint32_t i = 0; i < lv_obj_get_child_count(list); i++)
	{
		lv_obj_t* item = lv_obj_get_child(list, i);		//The checkbox or button being moved.
		if (item == prv_logo_container) { continue; }	//The logo stays put.

		lv_area_t item_area;							//Item position: (x1, y1) top left, (x2, y2) bottom right.
		lv_obj_get_coords(item, &item_area);

		/*
		 * Get the midpoint of the object on the y axis. From this calculate where the x
		 * should be given the constants at the top.
		 */
		int32_t half_height = lv_obj_get_height(item) / 2;
		float midpoint_y = item_area.y1 + half_height;
		float r_sqr = r * r;

		float distance_y = LV_CLAMP(-r, midpoint_y - b, r);		//Keeps sqrtf() from going negative.
		int32_t target_x = (int32_t)roundf(a - sqrtf((r * r) - (distance_y * distance_y)));

		/* x1 already includes the old shift, so add the remaining distance to it. */
		int32_t old_shift = lv_obj_get_style_translate_x(item, LV_PART_MAIN);
		int32_t new_shift = old_shift + target_x - item_area.x1;
		if (new_shift != old_shift)
		{
			lv_obj_set_style_translate_x(item, new_shift, LV_PART_MAIN);
		}

	}
}

static void prv_gauge_select_checkbox_handler(lv_event_t* e)
{
	lv_event_code_t event = lv_event_get_code(e);
	lv_obj_t* checkbox = lv_event_get_target_obj(e);
	bool checked = lv_obj_has_state(checkbox, LV_STATE_CHECKED);
	static bool last_was_long_press = false;

	if (event == LV_EVENT_DOUBLE_CLICKED)
	{
		prv_clear_all_checkboxes();
		return;
	}

	if (event == LV_EVENT_LONG_PRESSED)
	{
		/* We dont care what the state of the checkbox being long pressed is, make it or keep
		 * it checked and load all the selected gauges and return so we don't go through the
		 * single clicked handler.
		 */

		/* The above is true unless it's been deactivated, then we ignore the long press. */
		lv_obj_remove_state(checkbox, LV_STATE_CHECKED);
		uint8_t num_checked = prv_add_checked_checkbox(checkbox);
		if (num_checked >= 4)
		{
			if (lv_obj_is_checkable(checkbox))		//If it's not already deactivated...
			{
				prv_deactivate_all_checkboxes();
				lv_obj_set_checkable(checkbox, true); 			//Add this flag back for just the box that was long pressed.
				lv_obj_remove_state(checkbox, LV_STATE_CHECKED);			//Make sure it's checked.
			}
		}
		if (prv_view_gauges_event_cb != NULL)
		{
			prv_view_gauges_event_cb(e);
		}
		return;
	}

	if (event == LV_EVENT_SINGLE_CLICKED)
	{
		if (checked)
		{
			uint8_t num_checked = prv_add_checked_checkbox(checkbox);
			if (num_checked >= 4)
			{
				//Deactivate all the checkboxes.
				prv_deactivate_all_checkboxes();
			}
		}
		else
		{
			uint8_t num_checked = prv_remove_checked_checkbox(checkbox);
			/* If there's 3 checked that means there was 4 checked and we need to reactivate all the boxes. */
			if (num_checked == 3)
			{
				prv_activate_all_checkboxes();
			}
		}
	}
}

static void prv_deactivate_all_checkboxes()
{
	//Deactivate all the checkboxes.
	uint32_t child_idx = 0;
	lv_obj_t* child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	while (child_checkbox != NULL)
	{
		/* If it's not checked, disable it.*/
		if (!lv_obj_has_state(child_checkbox, LV_STATE_CHECKED))
		{
			lv_obj_set_checkable(child_checkbox, false);
		}
		child_idx++;
		child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	}
}

static void prv_activate_all_checkboxes()
{
	uint32_t child_idx = 0;
	lv_obj_t* child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	while (child_checkbox != NULL)
	{
		/* If the object is a checkbox, make it checkable again.*/
		if (lv_obj_has_class(child_checkbox, &lv_checkbox_class))
		{
			lv_obj_set_checkable(child_checkbox, true);
		}
		
		/* Increment the counter and get the next child object. */
		child_idx++;
		child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	}
}

static void prv_clear_all_checkboxes()
{
	/* Nullify all the checkboxes in the gauge select checkboxes array. */
	uint8_t counter = 0;
	while (prv_gauge_select_checkboxes[counter] != NULL)
	{
		lv_obj_t* checkbox = prv_gauge_select_checkboxes[counter];
		lv_obj_remove_state(checkbox, LV_STATE_CHECKED);
		prv_gauge_select_checkboxes[counter] = NULL;
		counter++;
		if (counter == 4) { break; }
	}

	/* Uncheck and activate all the checkboxes in the parent container. */
	uint32_t child_idx = 0;
	lv_obj_t* child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	while (child_checkbox != NULL)
	{
		/* If the object is a checkbox, clear its state.*/
		if (lv_obj_has_class(child_checkbox, &lv_checkbox_class))
		{
			lv_obj_set_state(child_checkbox, LV_STATE_CHECKED, false);		//Remove the checked state.			
			lv_obj_set_checkable(child_checkbox, true);	//Make it checkable.
		}

		/* Increment the counter and get the next child object. */
		child_idx++;
		child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	}
	
	prv_selected_checkboxes_count = 0;	//Reset the amount of selected checkboxes to 0.
}

static uint8_t prv_add_checked_checkbox(lv_obj_t* cb)
{
	if (prv_gauge_select_checkboxes[3] != NULL) { return 4; }		//Array is full and we cant add anymore without overwriting.

	/* Step through and see if it's already been added. */
	bool already_added = false;
	uint8_t counter = 0;
	for (counter = 0; counter < 4; counter++)
	{
		if (prv_gauge_select_checkboxes[counter] == NULL)
		{
			break;
		}
		if (prv_gauge_select_checkboxes[counter] == cb)
		{
			already_added = true;
			break;
		}
	}

	/* Add it to the array if it's not already in there. */
	if (already_added == false)
	{
		if (cb != NULL)
		{
			prv_gauge_select_checkboxes[counter] = cb;
		}
		else	//If cb was NULL we're not adding anything so decrement the counter.
		{
			counter--;
		}
	}
	return counter + 1;
}

static uint8_t prv_remove_checked_checkbox(lv_obj_t* cb)
{
	if (prv_gauge_select_checkboxes[0] == NULL) { return 0; }		//There's nothing in the array so we cant remove anything.
	
	/* Cycle through the array until we find it and remove it then bump the others down. */
	bool removed = false;
	uint8_t i = 0;
	for (uint8_t i = 0; i < 4; i++)
	{
		if (removed == true)
		{
			prv_gauge_select_checkboxes[i - 1] = prv_gauge_select_checkboxes[i];
			prv_gauge_select_checkboxes[i] = NULL;
		}
		if (prv_gauge_select_checkboxes[i] == cb)
		{
			prv_gauge_select_checkboxes[i] = NULL;
			removed = true;
		}
	}

	/* Count how many gauges are in the array. */
	uint8_t counter = 0;
	for (counter = 0; counter < 4; counter++)
	{
		if (prv_gauge_select_checkboxes[counter] == NULL)
		{
			break;
		}
	}
	return counter;
}




/**********		GLOBAL FUNCTION DEFINITIONS		**********/
void ui_checkboxes_load()
{
	if (prv_is_init == false)
	{
		return;
	}
	lv_scr_load(prv_main_scr);
	lv_obj_remove_event(prv_main_scr, 0);
}

void ui_checkboxes_init(lv_obj_t* parent)
{
	if (prv_is_init)
	{
		return;	//Already created all the object, dont need to again.
	}
	/*MAIN SCREEN.*/
	prv_main_scr = parent;

	/*CHECKBOXES CONTAINER. (page 1)*/
	prv_gauge_select_btn_container = lv_obj_create(prv_main_scr);
	lv_obj_set_size(prv_gauge_select_btn_container, 480, 480);
	lv_obj_set_style_pad_top(prv_gauge_select_btn_container, 90, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_bottom(prv_gauge_select_btn_container, 100, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_right(prv_gauge_select_btn_container, 40, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_left(prv_gauge_select_btn_container, 40, LV_STATE_DEFAULT);
	lv_obj_set_style_bg_color(prv_gauge_select_btn_container, lv_color_hex(UI_COLOR_BLACK), LV_STATE_DEFAULT);
	lv_obj_set_style_border_color(prv_gauge_select_btn_container, lv_color_hex(UI_COLOR_RED), 2);
	lv_obj_set_style_border_width(prv_gauge_select_btn_container, 0, LV_STATE_DEFAULT);
	lv_obj_set_layout(prv_gauge_select_btn_container, LV_LAYOUT_FLEX);
	lv_obj_set_flex_flow(prv_gauge_select_btn_container, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_gauge_select_btn_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_SPACE_EVENLY);
	lv_obj_set_scroll_dir(prv_gauge_select_btn_container, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(prv_gauge_select_btn_container, LV_SCROLLBAR_MODE_OFF);
	lv_obj_add_event_cb(prv_gauge_select_btn_container, prv_curve_list_handler, LV_EVENT_SCROLL, NULL);
	lv_obj_add_event_cb(prv_gauge_select_btn_container, prv_curve_list_handler, LV_EVENT_LAYOUT_CHANGED, NULL);

	/* HEADER LOGO. */
	prv_logo_container = lv_obj_create(prv_gauge_select_btn_container);
	lv_obj_set_floating(prv_logo_container, true);		//Ignores the flex layout and does not scroll.
	lv_obj_align(prv_logo_container, LV_ALIGN_TOP_MID, 0, -90);
	lv_obj_set_scrollable(prv_logo_container, false);
	lv_obj_set_scrollbar_mode(prv_logo_container, LV_SCROLLBAR_MODE_OFF);
	lv_obj_set_size(prv_logo_container, 480, 100);
	lv_obj_set_style_pad_all(prv_logo_container, 0, LV_STATE_DEFAULT);
	lv_obj_set_style_bg_color(prv_logo_container, lv_color_hex(UI_COLOR_BLACK), LV_STATE_DEFAULT);	//Items scroll behind the logo.
	lv_obj_set_style_bg_opa(prv_logo_container, LV_OPA_COVER, LV_STATE_DEFAULT);
	lv_obj_set_style_border_width(prv_logo_container, 0, LV_STATE_DEFAULT);

	lv_obj_t* logo_text = lv_arclabel_create(prv_logo_container);
	lv_obj_set_size(logo_text, 480, 480);			//Full screen size, so the arc shares the screen's center.
	lv_obj_align(logo_text, LV_ALIGN_TOP_MID, 0, 0);
	lv_arclabel_set_radius(logo_text, 215);			//Screen center to the middle of the text. Lower = further from the edge.
	lv_arclabel_set_angle_start(logo_text, 225);	//270 is the top, so this spans 270 +/- 45 degrees.
	lv_arclabel_set_angle_size(logo_text, 90);
	lv_arclabel_set_dir(logo_text, LV_ARCLABEL_DIR_CLOCKWISE);
	lv_arclabel_set_text_horizontal_align(logo_text, LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_text_vertical_align(logo_text, LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_text(logo_text, "CANgauge");
	lv_obj_set_style_text_color(logo_text, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_set_style_text_font(logo_text, &museo_moderno_black_30, 0);
	lv_obj_set_style_text_letter_space(logo_text, 3, 0);

	lv_obj_t* subtext = lv_label_create(prv_logo_container);
	lv_obj_align(subtext, LV_ALIGN_CENTER, 0, 5);
	lv_label_set_text(subtext, "OBDII");
	lv_obj_set_style_text_align(subtext, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_style_text_color(subtext, lv_color_hex(UI_COLOR_WHITE), 0);
	prv_museo_moderno_reg_16 = cg_fonts_get_builtin_font("Museo Moderno", 16);
	lv_obj_set_style_text_font(subtext, prv_museo_moderno_reg_16, 0);
	lv_obj_set_style_text_opa(subtext, 100, 0);

	/* Gradient: solid from the top down to the first label, then fades out. */
	lv_obj_update_layout(subtext);		//So the label's position is known.
	int32_t solid_stop = lv_obj_get_y(subtext) * 255 / lv_obj_get_height(prv_logo_container);	//0 = top, 255 = bottom.
	lv_obj_set_style_radius(prv_logo_container, 0, LV_PART_MAIN);
	lv_obj_set_style_bg_grad_color(prv_logo_container, lv_color_hex(UI_COLOR_BLACK), LV_PART_MAIN);
	lv_obj_set_style_bg_grad_dir(prv_logo_container, LV_GRAD_DIR_VER, LV_PART_MAIN);
	lv_obj_set_style_bg_main_stop(prv_logo_container, solid_stop, LV_PART_MAIN);
	lv_obj_set_style_bg_grad_stop(prv_logo_container, 255, LV_PART_MAIN);
	lv_obj_set_style_bg_main_opa(prv_logo_container, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_bg_grad_opa(prv_logo_container, LV_OPA_TRANSP, LV_PART_MAIN);

	/* VIEW BUTTON. */
	prv_view_btn = ui_helpers_create_btn_with_text(prv_gauge_select_btn_container, LV_SYMBOL_EYE_OPEN "  View", LV_FONT_DEFAULT);
	lv_obj_set_style_bg_color(prv_view_btn, lv_color_hex(UI_COLOR_BLACK), 0);
	lv_obj_set_style_bg_color(prv_view_btn, lv_color_hex(UI_COLOR_DARK_GRAY), LV_STATE_PRESSED);
	lv_obj_set_style_border_color(prv_view_btn, lv_color_hex(UI_COLOR_DARK_GRAY), 0);
	lv_obj_set_style_border_width(prv_view_btn, 2, 0);
	lv_obj_set_style_radius(prv_view_btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_width(prv_view_btn, lv_pct(80));

	/* CLEAR BUTTON. */
	prv_clear_btn = ui_helpers_create_btn_with_text(prv_gauge_select_btn_container, LV_SYMBOL_REFRESH	"  Clear", LV_FONT_DEFAULT);
	lv_obj_set_style_bg_color(prv_clear_btn, lv_color_hex(UI_COLOR_BLACK), 0);
	lv_obj_set_style_bg_color(prv_clear_btn, lv_color_hex(UI_COLOR_DARK_GRAY), LV_STATE_PRESSED);
	lv_obj_set_style_border_color(prv_clear_btn, lv_color_hex(UI_COLOR_DARK_GRAY), 0);
	lv_obj_set_style_border_width(prv_clear_btn, 2, 0);
	lv_obj_set_style_radius(prv_clear_btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_width(prv_clear_btn, lv_pct(80));
	lv_obj_add_event_cb(prv_clear_btn, prv_clear_all_checkboxes, LV_EVENT_SINGLE_CLICKED, NULL);

	prv_is_init = true;
}

void ui_checkboxes_delete()
{
	prv_clear_all_checkboxes();
	lv_obj_delete_async(prv_main_scr);
	prv_is_init = false;

}

void ui_checkboxes_create_cb(const char* name)
{
	lv_obj_t* checkbox = ui_helpers_create_checkbox_with_text(prv_gauge_select_btn_container, name, LV_FONT_DEFAULT);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_SINGLE_CLICKED, prv_gauge_select_checkboxes);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_DOUBLE_CLICKED, NULL);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_LONG_PRESSED, prv_gauge_select_checkboxes);
	lv_obj_move_foreground(prv_view_btn);
	lv_obj_move_foreground(prv_clear_btn);
	lv_obj_move_foreground(prv_logo_container);	//Keeps the logo drawn above the checkboxes.
}

void ui_delete_gauge_select_checkboxes()
{
	lv_obj_clean(prv_gauge_select_btn_container);
}

void ui_gauges_set_view_btn_cb(lv_event_cb_t func) 
{ 
	prv_view_gauges_event_cb = func;	
	lv_obj_add_event_cb(prv_view_btn, func, LV_EVENT_SINGLE_CLICKED, prv_gauge_select_checkboxes);
}

