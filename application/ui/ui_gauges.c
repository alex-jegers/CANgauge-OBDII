/**********     INCLUDES        **********/
#include "ui_gauges.h"
#include "ui_gauges_prv.h"
#include "ui_settings.h"
#include "ui_helpers/fonts/cg_fonts.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/**********		DEFINES		**********/
#define PRV_HIDDEN_GAUGE_TOTAL_TICKS		300
/**********		EXTERNAL VARIABLE DEFINITIONS		**********/

/**********		STATIC VARIABLES		**********/
static bool prv_is_init = false;
static lv_obj_t* prv_gauge_select_checkboxes[4];	//Holds pointers to the gauge select checkboxes that are checked.
static uint8_t prv_num_gauges = 0;					//Application sets this before calling load gauge.
static uint8_t prv_selected_checkboxes_count = 0;		//Tracks how many checkboxes are currently checked.
static lv_anim_t _gauge_demo_animation;				//Animation that runs in demo mode, used to test new gauges


/* UI Objects. */
static lv_obj_t* prv_main_scr;						//The parent object.
static lv_obj_t* prv_gauge_select_btn_container;	//The container that holds the checkboxes.
static lv_obj_t* prv_options_btn_container;			//The container that holds the options buttons.
static lv_obj_t* prv_graph_container;				//Container for data logging data graph and file mgmt.
static lv_obj_t* prv_refresh_btn;					//The refresh button.
static lv_obj_t* prv_view_btn;						//The view button.
static lv_obj_t* prv_clear_btn;						//The clear button. 

/* Internal Event Handlers */
static void prv_gauge_select_checkbox_handler(lv_event_t* e);
static void prv_clear_btn_handler(lv_event_t* e);
static void prv_gauge_pressed_hanlder(lv_event_t* e);


/* External Event Handlers */
static lv_event_cb_t prv_view_gauges_event_cb = NULL;

/*All the info for the gauge currently being displayed.*/
static lv_obj_t* _gauge_scr;			//The screen being the parent to the lv_scale that is the gauge.
static lv_obj_t* _gauge[4];				//The lv_scale that is the gauge. 
static lv_obj_t* _gauge_needle[4];			//The lv_line that acts as the needle, set to -1 if not using a needle.
static lv_obj_t* _gauge_data_lbl[4];		//The label on the gauge face that displays the number on the gauge.
static lv_obj_t* _gauge_info_lbl[4];		//Label that tells the user about what data is being displayed.
static lv_obj_t* gauge_units_lbl[4];
static float prv_gauge_min[4];			//To replace the scaling factor with map().
static float prv_gauge_max[4];			//To replace the scaling factor with map().
static float _gauge_scaling_factor[4];	//How the value is multiplied by when decimals are needed.
static void (*prv_gauge_single_clicked_cb)(lv_event_t* e) = NULL;
static void (*prv_gauge_long_pressed_cb)(lv_event_t* e) = NULL;



/*Event function pointers.*/
static lv_event_cb_t _scr_load_cb = NULL;


/**********		STATIC FUNCTION DECLRATIONS		**********/
static void _scr_load_handler(lv_event_t* e);
static void _gauge_anim_map(void* obj, int32_t val);
static void prv_deactivate_all_checkboxes();				//Removes the checkable flag from all the checkboxes in the parent container.
static void prv_activate_all_checkboxes();
static void prv_clear_all_checkboxes();						//Clears the checked state of all boxes, activates them, and nullifys the checkboxes array.
static uint8_t prv_add_checked_checkbox(lv_obj_t* cb);		//Adds a checkbox to the checkboxes array, returns the number of checkboxes in the array.
static uint8_t prv_remove_checked_checkbox(lv_obj_t* cb);	//Removes a checkbox from the list of checked checkboxes, returns the number of boxes in the array.
static int32_t prv_round_i(int32_t val, int32_t nearest);	//Rounds val to the nearest 5, 10 ,100, etc.
static void _load_gauge(int32_t min_val, int32_t max_val, const char* primary_lbl, const char* secondary_lbl, uint8_t gauge_idx);
static void _load_gauge_old(int32_t min_val, int32_t max_val, const char* primary_lbl, const char* secondary_lbl, uint8_t gauge_idx);


/**********		STATIC FUNCTION DEFINITIONS		**********/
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
			if (lv_obj_has_flag(checkbox, LV_OBJ_FLAG_CHECKABLE))		//If it's not already deactivated...
			{
				prv_deactivate_all_checkboxes();
				lv_obj_add_flag(checkbox, LV_OBJ_FLAG_CHECKABLE);			//Add this flag back for just the box that was long pressed.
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
			lv_obj_remove_flag(child_checkbox, LV_OBJ_FLAG_CHECKABLE);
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
			lv_obj_add_flag(child_checkbox, LV_OBJ_FLAG_CHECKABLE);
		}
		
		/* Increment the counter and get the next child object. */
		child_idx++;
		child_checkbox = lv_obj_get_child(prv_gauge_select_btn_container, child_idx);
	}
}

static void prv_clear_btn_handler(lv_event_t* e)
{
	prv_clear_all_checkboxes();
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
			lv_obj_add_flag(child_checkbox, LV_OBJ_FLAG_CHECKABLE);			//Make it checkable.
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

static int32_t prv_round_i(int32_t val, int32_t nearest)
{
	int32_t x = nearest / 2;
	if (val > 0) { val = (val + x) / nearest * nearest; }
	else { val = ((val - x) / nearest) * nearest; }
	return val;
}

static void prv_gauge_pressed_hanlder(lv_event_t* e)
{
	lv_event_code_t event_code = lv_event_get_code(e);
	if (event_code == LV_EVENT_SINGLE_CLICKED)
	{
		ui_gauges_load();
		for (uint8_t x = 0; x < 4; x++)
		{
			if (_gauge[x] == NULL)
			{
				break;
			}
			char** tick_label_str_list = lv_obj_get_user_data(_gauge[x]);
			for (uint8_t i = 0; i < 16; i++)
			{
				char* string = tick_label_str_list[i];
				if (string == NULL)
				{
					free(tick_label_str_list);
					break;
				}
				free(string);
				tick_label_str_list[i] = NULL;
			}
		}

		
		lv_obj_clean(_gauge_scr);
		_gauge[0] = NULL;
		_gauge[1] = NULL;
		_gauge[2] = NULL;
		_gauge[3] = NULL;

		lv_anim_delete_all();			//Delete all animations in case we're in demo mode.

		prv_num_gauges = 0;

		/*Check if there's a function CB assign and call it if there is.*/
		if (prv_gauge_single_clicked_cb != NULL)
		{
			prv_gauge_single_clicked_cb(e);
		}
	}

	if (event_code == LV_EVENT_LONG_PRESSED)
	{
		if (prv_gauge_long_pressed_cb != NULL)
		{
			prv_gauge_long_pressed_cb(e);
		}
	}
}

static void _scr_load_handler(lv_event_t* e)
{
	if (_scr_load_cb != NULL)
	{
		_scr_load_cb(e);
	}
}

static void _gauge_anim_map(void* obj, int32_t val)
{
	//ui_gauges_set_gauge_value((float)val / _gauge_scaling_factor);
}

static void _load_gauge(int32_t min_val, int32_t max_val, const char* primary_lbl, const char* secondary_lbl, uint8_t gauge_idx)
{
	if (gauge_idx >= prv_num_gauges) { return; }

	lv_obj_set_scrollbar_mode(_gauge_scr, LV_SCROLLBAR_MODE_OFF);
	lv_obj_remove_flag(_gauge_scr, LV_OBJ_FLAG_SCROLLABLE);

	/* Look up tables for formatting -> [How many gauges total][current gauge index]. */
	const int32_t span_lut[4][4] = {
		{270, 0, 0, 0 },
		{154, 154, 0, 0 },
		{100, 100, 100, 0 },
		{60, 60, 60, 60 } };

	const int32_t start_lut[4][4] = { {135, 0, 0, 0,},
		{103, 283, 0, 0},
		{220, 100, -20, 0 },
		{195, 285, 105, 15 } };


	
	/* Figure out our range. */
	const float major_tick_steps_lut[] = {0.2, 0.25, 0.5, 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 100000};
	const uint8_t num_major_ticks_lut[4] = { 9, 5, 3, 3 };
	const uint8_t total_visible_ticks_lut[4] = { 17, 9, 3, 3 };
	
	/* Round the min val to the nearest 5. */
	int32_t range = max_val - min_val;
	if (range < 0)
	{
		int32_t min_val_temp = min_val;
		min_val = max_val;
		max_val = min_val_temp;
	}
	uint32_t rounding_factor = 5;
	if (abs(range) >= 500) { rounding_factor = 1000; }
	else if (abs(range) >= 100) { rounding_factor = 100; }
	else if (abs(range) >= 50) { rounding_factor = 10; }
	min_val = prv_round_i(min_val, rounding_factor);
	float min_val_f = (float)min_val;
	float max_val_f = (float)max_val;

	/* Create the functional gauge and make it invisible. */
	uint32_t span = span_lut[prv_num_gauges - 1][gauge_idx];
	uint32_t start = start_lut[prv_num_gauges - 1][gauge_idx];
	_gauge[gauge_idx] = ui_helpers_create_gauge(_gauge_scr, PRV_HIDDEN_GAUGE_TOTAL_TICKS, 20, span, start, &_gauge_needle[gauge_idx]);
	lv_obj_set_style_arc_width(_gauge[gauge_idx], 0, LV_PART_MAIN);
	lv_obj_set_style_line_width(_gauge[gauge_idx], 0, LV_PART_INDICATOR);
	lv_obj_set_style_line_width(_gauge[gauge_idx], 0, LV_PART_ITEMS);
	lv_scale_set_label_show(_gauge[gauge_idx], false);

	/*** VISIBLE GAUGE ***/
	uint8_t num_major_ticks = num_major_ticks_lut[prv_num_gauges - 1];
	uint8_t num_visible_ticks = total_visible_ticks_lut[prv_num_gauges - 1];
	uint8_t major_tick_interval = num_visible_ticks / num_major_ticks;
	if (num_visible_ticks % num_major_ticks != 0) { major_tick_interval++; }
	lv_obj_t* visible_gauge = ui_helpers_create_gauge(_gauge_scr, num_visible_ticks, major_tick_interval, span, start, NULL);
	lv_obj_move_background(visible_gauge);
	//lv_obj_set_style_arc_width(visible_gauge, 0, LV_PART_MAIN);
	//lv_obj_set_style_line_width(visible_gauge, 0, LV_PART_INDICATOR);
	//lv_obj_set_style_line_width(visible_gauge, 0, LV_PART_ITEMS);
	//lv_scale_set_label_show(visible_gauge, false);


	/* Figure out how much to increment each major tick mark by. */

	float last_max = min_val_f + (major_tick_steps_lut[0] * num_major_ticks);
	float tick_inc = major_tick_steps_lut[0];
	for (uint8_t i = 1; i < sizeof(major_tick_steps_lut) / sizeof(float); i++)
	{
		float next_max = min_val_f + (major_tick_steps_lut[i] * (num_major_ticks - 1));
		last_max = min_val_f + (tick_inc * (num_major_ticks - 1));
		float last_diff = fabsf(last_max - max_val_f);
		float next_diff = fabsf(next_max - max_val_f);
		if (next_diff < last_diff) { tick_inc = major_tick_steps_lut[i]; }
	}

	/* Create the list of tick labels and set the new max value. */
	uint8_t string_list_length = num_major_ticks + 1;	//Plus 1 for the NULL terminator
	uint32_t string_list_size = string_list_length * sizeof(char*);
	char** string_list = malloc(string_list_size);		//The list that holds the strings.
	lv_memset(string_list, 0, string_list_size);
	lv_obj_set_user_data(_gauge[gauge_idx], string_list);
	for (uint8_t x = 0; x < string_list_length - 1; x++)
	{
		const uint8_t tick_label_size = 10;
		char* tick_label = (char*)malloc(tick_label_size);	//Make some memory for the actual label.
		float label_value = min_val_f + ((float)x * tick_inc);
		max_val_f = label_value;									//On the last iteration of the loop this will store what the actual visible gauges' max value is.
		if (tick_inc < 1)
		{
			snprintf(tick_label, tick_label_size, "%.2f", label_value);
			string_list[x] = tick_label;
			continue;
		}
		if (tick_inc >= 1000)
		{
			label_value /= 1000;
			snprintf(tick_label, tick_label_size, "%.1fk", label_value);
			string_list[x] = tick_label;
			continue;
		}
		/* If it made it to this point the tick inc is between 1 and 999. */
		if (label_value >= 1000)
		{
			label_value /= 1000;
			snprintf(tick_label, tick_label_size, "%.2fk", label_value);
			string_list[x] = tick_label;
			continue;
		}
		/* The default for tick inc between 1 and 999 and a value less than 1000. */
		snprintf(tick_label, tick_label_size, "%.0f", label_value);
		string_list[x] = tick_label;

	}
	/* If the gauge is counter clockwise we need to reverse the string list. */
	if (range < 0)
	{
		for (uint8_t i = 0; i < string_list_length / 2; i++) {
			char* tmp = string_list[i];
			string_list[i] = string_list[string_list_length - 2 - i];
			string_list[string_list_length - 2 - i] = tmp;
		}
		prv_gauge_min[gauge_idx] = max_val_f;
		prv_gauge_max[gauge_idx] = min_val_f;
	}
	else
	{
		prv_gauge_min[gauge_idx] = min_val_f;
		prv_gauge_max[gauge_idx] = max_val_f;
	}
	lv_scale_set_text_src(visible_gauge, (const char**)string_list);

	
	/* Data label is the label that actually displays the value of the data. */
	const int32_t data_lbl_pos_y_lut[4][4] = {
		{0, 0, 0, 0 },
		{0, 0, 0, 0 },
		{-65, 20, 20, 0 },
		{-65, -65, 65, 65 } };

	const int32_t data_lbl_pos_x_lut[4][4] = {
		{0, 0, 0, 0 },
		{-75, 75, 0, 0 },
		{0, -80, 80, 0 },
		{-60, 60, -60, 60 } };

	const lv_font_t* data_lbl_font_lut[4] = {
		&lv_font_montserrat_42,
		&lv_font_montserrat_42,
		&lv_font_montserrat_42,
		&lv_font_montserrat_34 };

	int32_t data_lbl_pos_x = data_lbl_pos_x_lut[prv_num_gauges - 1][gauge_idx];
	int32_t data_lbl_pos_y = data_lbl_pos_y_lut[prv_num_gauges - 1][gauge_idx];
	lv_font_t* data_font = data_lbl_font_lut[prv_num_gauges - 1];
	_gauge_data_lbl[gauge_idx] = lv_label_create(_gauge_scr);
	lv_obj_align(_gauge_data_lbl[gauge_idx], LV_ALIGN_CENTER, data_lbl_pos_x, data_lbl_pos_y);
	lv_label_set_text(_gauge_data_lbl[gauge_idx], "");
	lv_obj_set_style_text_font(_gauge_data_lbl[gauge_idx], data_font, LV_PART_MAIN);
	lv_obj_set_style_text_color(_gauge_data_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_obj_set_style_text_align(_gauge_data_lbl[gauge_idx], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);


	/* Desc label describes what's being displayed (i.e. Boost Pressure, Coolant Temp, etc. */
	const int32_t desc_lbl_pos_x_lut[4][4] = {
		{0, 0, 0, 0 },
		{-216, 216, 0, 0 },
		{0, -190, 190, 0 },
		{-155, 155, -155, 155 } };

	const int32_t desc_lbl_pos_y_lut[4][4] = {
		{216, 0, 0, 0 },
		{0, 0, 0, 0 },
		{-220, 110, 110, 0 },
		{-155, -155, 155, 155 } };

	const int32_t desc_lbl_angle_start_lut[4][4] = {
		{270, 0, 0, 0 },
		{0, 180, 0, 0 },
		{90, 330, 210, 0 },
		{45, 135, -45, -135 } };

	const int8_t desc_lbl_letter_spacing_lut[4] = { 4, 4, 4, 0 };

	const lv_arclabel_dir_t desc_lbl_direction_lut[4][4] = {
		{LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, 0, 0, 0 },
		{LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, 0, 0 },
		{LV_ARCLABEL_DIR_CLOCKWISE, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, 0 },
		{LV_ARCLABEL_DIR_CLOCKWISE, LV_ARCLABEL_DIR_CLOCKWISE, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE, LV_ARCLABEL_DIR_COUNTER_CLOCKWISE } };

	const int32_t desc_lbl_width = 400;
	const int32_t desc_lbl_height = 400;
	const int32_t desc_lbl_radius = 240;
	uint8_t desc_lbl_letter_spacing = desc_lbl_letter_spacing_lut[prv_num_gauges - 1];
	int32_t desc_lbl_pos_x = desc_lbl_pos_x_lut[prv_num_gauges - 1][gauge_idx];
	int32_t desc_lbl_pos_y = desc_lbl_pos_y_lut[prv_num_gauges - 1][gauge_idx];
	int32_t desc_lbl_angle_start = desc_lbl_angle_start_lut[prv_num_gauges - 1][gauge_idx];
	lv_arclabel_dir_t desc_lbl_direction = desc_lbl_direction_lut[prv_num_gauges - 1][gauge_idx];

	_gauge_info_lbl[gauge_idx] = lv_arclabel_create(_gauge_scr);
	lv_obj_set_size(_gauge_info_lbl[gauge_idx], desc_lbl_width, desc_lbl_height);
	lv_obj_align(_gauge_info_lbl[gauge_idx], LV_ALIGN_CENTER, desc_lbl_pos_x, desc_lbl_pos_y);
	lv_obj_set_style_text_letter_space(_gauge_info_lbl[gauge_idx], desc_lbl_letter_spacing, LV_PART_MAIN);
	lv_obj_set_style_text_color(_gauge_info_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_arclabel_set_text(_gauge_info_lbl[gauge_idx], primary_lbl);
	float offset_y = sin((float)((float)desc_lbl_angle_start * 3.14 / 180.0));
	float offset_x = cos((float)((float)desc_lbl_angle_start * 3.14 / 180.0));
	lv_arclabel_set_center_offset_y(_gauge_info_lbl[gauge_idx], desc_lbl_radius * offset_y);
	lv_arclabel_set_center_offset_x(_gauge_info_lbl[gauge_idx], desc_lbl_radius * offset_x);
	lv_arclabel_set_angle_start(_gauge_info_lbl[gauge_idx], desc_lbl_angle_start);
	lv_arclabel_set_radius(_gauge_info_lbl[gauge_idx], desc_lbl_radius);
	lv_arclabel_set_text_vertical_align(_gauge_info_lbl[gauge_idx], LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_text_horizontal_align(_gauge_info_lbl[gauge_idx], LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_dir(_gauge_info_lbl[gauge_idx], desc_lbl_direction);
	lv_obj_set_style_text_font(_gauge_info_lbl[gauge_idx], &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_move_foreground(_gauge_info_lbl[gauge_idx]);

	/* Make the label that displays the units. */
	gauge_units_lbl[gauge_idx] = lv_label_create(_gauge_scr);
	int32_t units_lbl_pos_y = data_lbl_pos_y + 30;
	int32_t units_lbl_pos_x = data_lbl_pos_x;

	lv_label_set_text(gauge_units_lbl[gauge_idx], secondary_lbl);
	lv_obj_set_style_text_font(gauge_units_lbl[gauge_idx], &lv_font_montserrat_20, LV_PART_MAIN);
	lv_obj_set_style_text_color(gauge_units_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_obj_set_style_text_align(gauge_units_lbl[gauge_idx], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
	lv_obj_align(gauge_units_lbl[gauge_idx], LV_ALIGN_CENTER, units_lbl_pos_x, units_lbl_pos_y);

	/* Do this if were on the last gauge to be loaded in. */
	if (gauge_idx == prv_num_gauges - 1)
	{
		/* Cicle in the middle to cover up the needle line. */
		lv_obj_t* circle = lv_obj_create(_gauge_scr);
		lv_obj_set_size(circle, 240, 240);
		lv_obj_center(circle);
		lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
		lv_obj_set_style_bg_color(circle, UI_COLOR_BLACK, 0);
		lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
		lv_obj_set_style_border_width(circle, 0, LV_PART_MAIN);
		/* Move all the labels in front. */
		for (uint8_t x = 0; x < prv_num_gauges; x++)
		{
			lv_obj_move_foreground(_gauge_info_lbl[x]);
			lv_obj_move_foreground(_gauge_data_lbl[x]);
			lv_obj_move_foreground(gauge_units_lbl[x]);
		}

		/* Draw a line or 2 to divide the gauges. */
		if (prv_num_gauges == 2 || prv_num_gauges == 4)
		{

			lv_obj_t* divider_line = lv_obj_create(_gauge_scr);
			lv_obj_set_size(divider_line, 7, 400);
			lv_obj_set_style_bg_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_set_style_border_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_center(divider_line);
		}
		if (prv_num_gauges == 4)
		{

			lv_obj_t* divider_line = lv_obj_create(_gauge_scr);
			lv_obj_set_size(divider_line, 400, 7);
			lv_obj_set_style_bg_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_set_style_border_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_center(divider_line);
		}
		if (prv_num_gauges == 3)
		{
			/*Create an array for the points of the line*/
			static lv_point_precise_t line_points1[] = { {0, 200}, {0, 0} };
			static lv_point_precise_t line_points2[] = { {0, 0}, {173, 100}, {346, 0} };

			/*Create style*/
			static lv_style_t style_line;
			lv_style_init(&style_line);
			lv_style_set_line_width(&style_line, 7);
			lv_style_set_line_color(&style_line, UI_COLOR_GRAY);
			lv_style_set_line_rounded(&style_line, true);

			/*Create a line and apply the new style*/
			lv_obj_t* line1;
			lv_obj_t* line2;
			line1 = lv_line_create(_gauge_scr);
			line2 = lv_line_create(_gauge_scr);
			//lv_obj_set_size(line1, 400, 400);
			//lv_obj_set_size(line2, 400, 400);
			lv_line_set_points(line1, line_points1, 2);     /*Set the points*/
			lv_line_set_points(line2, line_points2, 3);     /*Set the points*/
			lv_obj_add_style(line1, &style_line, 0);
			lv_obj_add_style(line2, &style_line, 0);
			lv_obj_align(line1, LV_ALIGN_CENTER, 0, 100);
			lv_obj_align(line2, LV_ALIGN_CENTER, 0, -50);
			lv_obj_move_foreground(line1);
			lv_obj_move_foreground(line2);
		}
	}

	/* Apply the event callback to all the children of _gauge_scr so
	when anything on the screen is pressed it will fire the event and we can
	close the gauge screen. */
	lv_obj_add_event_cb(_gauge_scr, prv_gauge_pressed_hanlder, LV_EVENT_SINGLE_CLICKED, NULL);
	lv_obj_add_event_cb(_gauge_scr, prv_gauge_pressed_hanlder, LV_EVENT_LONG_PRESSED, NULL);
	for (uint32_t child = 0;; child++)
	{
		lv_obj_t* obj = lv_obj_get_child(_gauge_scr, child);
		if (obj == NULL)
		{
			break;
		}
		lv_obj_add_event_cb(obj, prv_gauge_pressed_hanlder, LV_EVENT_SINGLE_CLICKED, NULL);
		lv_obj_add_event_cb(obj, prv_gauge_pressed_hanlder, LV_EVENT_LONG_PRESSED, NULL);
	}

}

static void _load_gauge_old(int32_t min_val, int32_t max_val, const char* primary_lbl, const char* secondary_lbl, uint8_t gauge_idx)
{
	lv_obj_set_scrollbar_mode(_gauge_scr, LV_SCROLLBAR_MODE_OFF);
	lv_obj_remove_flag(_gauge_scr, LV_OBJ_FLAG_SCROLLABLE);

	/**
	 * Determine the scaling factor and if we need a second, hidden gauge.
	 * If gauges have less than 100 tick marks the needle motion isn't smooth going from tick to tick.
	 * If a gauge has more than 500 tick marks performance starts to degrade bc LVGL tries to render
	 * all 500 tick marks even if the minor ticks arent visible.
	 */

	int32_t number_of_ticks = abs(max_val - min_val);

	/* Make sure min and max are factors of 10 if there's more than 25 total ticks. */
	if (number_of_ticks >= 25)
	{
		if (max_val > min_val)
		{
			max_val -= (max_val % 10);
			min_val -= (min_val % 10);
		}
		else
		{
			min_val -= (min_val % 10);
			max_val -= (max_val % 10);
		}
		number_of_ticks = abs(max_val - min_val);
	}

	int32_t og_max = max_val;
	int32_t og_min = min_val;
	_gauge_scaling_factor[gauge_idx] = 1.0;
	while (number_of_ticks < 100)
	{
		max_val *= 10;
		min_val *= 10;
		_gauge_scaling_factor[gauge_idx] *= 10;
		number_of_ticks = abs(max_val - min_val);
	}

	while (number_of_ticks > 500)
	{
		max_val /= 10;
		min_val /= 10;
		_gauge_scaling_factor[gauge_idx] /= 10;
		number_of_ticks = abs(max_val - min_val);
	}

	/**
	 *  Determine the starting position and total angle span based on
	 * how many gauges there are going to be total and which one were
	 * creating right now.
	 */
	uint32_t span = 0;
	int32_t start = 0;
	switch (prv_num_gauges) {
		/* If there's only one gauge we dont need to check the index.*/
		case 1:
			span = 270;
			start = 135;
			break;
		case 2:
			span = 154;
			start = (gauge_idx * 180) + 103;
			break;

		case 3: //Break into thirds.
			span = 100;			//120 degrees per gauge.
			if (gauge_idx == 0) {  start = 210; }
			else if (gauge_idx == 1) { start = -30; }
			else if (gauge_idx == 2) { start = 90; }
			start += 10;
			break;
		case 4:
			/** 
			*	Want:
			*	Index 0 --> Rotated 180.
			*	Index 1 --> Rotated 270.
			*	Index 2 --> Rotated 90.
			*	Index 3 --> Rotated 0.
			*/
			span = 60;
			if (gauge_idx == 0) { start = 180; }
			else if (gauge_idx == 1) { start = 270; }
			else if (gauge_idx == 2) { start = 90;  }
			else if (gauge_idx == 3) { start = 0;  }
			start += 15;
			break;

		default:
			break;
	}

	/* For values with decimal points or small range we need 2 gauges, one hidden that's scaled up and one visible
	with the values that were given. */
	if ((uint32_t)_gauge_scaling_factor[gauge_idx] > 1)
	{
		lv_obj_t* visible_gauge = ui_helpers_create_gauge_old(_gauge_scr, og_min, og_max, span, start, NULL);
		_gauge[gauge_idx] = ui_helpers_create_gauge_old(_gauge_scr, min_val, max_val, span, start, &_gauge_needle[gauge_idx]);
		lv_obj_set_style_arc_width(_gauge[gauge_idx], 0, LV_PART_MAIN);
		lv_obj_set_style_line_width(_gauge[gauge_idx], 0, LV_PART_INDICATOR);
		lv_obj_set_style_line_width(_gauge[gauge_idx], 0, LV_PART_ITEMS);
		lv_scale_set_label_show(_gauge[gauge_idx], false);
	}
	else
	{
		_gauge[gauge_idx] = ui_helpers_create_gauge_old(_gauge_scr, min_val, max_val, span, start, &_gauge_needle[gauge_idx]);
	}

	/* Make the label that shows the data. */
	_gauge_data_lbl[gauge_idx] = lv_label_create(_gauge_scr);
	int32_t data_lbl_pos_y = 0;
	int32_t data_lbl_pos_x = 0;
	lv_font_t* data_font = &lv_font_montserrat_42;
	if (prv_num_gauges == 2)
	{
		data_lbl_pos_y = 0;
		data_lbl_pos_x = 75;
		data_font = &lv_font_montserrat_42;
		if (gauge_idx == 0) { data_lbl_pos_x *= -1; }
	}
	else if (prv_num_gauges == 3)
	{
		/* This is for 1 & 2. X is just the negative of the other. */
		data_lbl_pos_x = 80;
		data_lbl_pos_y = 20;
		switch (gauge_idx)
		{
		case 0:
			data_lbl_pos_x = 0;
			data_lbl_pos_y = -65;
			break;
		case 2:
			data_lbl_pos_x *= -1;
			break;
		}
	}
	else if (prv_num_gauges == 4)
	{
		data_lbl_pos_x = -60;
		data_lbl_pos_y = -65;
		data_font = &lv_font_montserrat_34;
		switch (gauge_idx)
		{
		case 0:
			break;
		case 1:
			data_lbl_pos_x *= -1;
			break;
		case 2:
			data_lbl_pos_y *= -1;
			break;
		case 3:
			data_lbl_pos_x *= -1;
			data_lbl_pos_y *= -1;
			break;
		}
	}
	lv_obj_align(_gauge_data_lbl[gauge_idx], LV_ALIGN_CENTER, data_lbl_pos_x, data_lbl_pos_y);
	lv_label_set_text(_gauge_data_lbl[gauge_idx], "");
	lv_obj_set_style_text_font(_gauge_data_lbl[gauge_idx], data_font, LV_PART_MAIN);
	lv_obj_set_style_text_color(_gauge_data_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_obj_set_style_text_align(_gauge_data_lbl[gauge_idx], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
	
	/* Make the label that says what is being displayed. */
	_gauge_info_lbl[gauge_idx] = lv_arclabel_create(_gauge_scr);
	int32_t desc_lbl_pos_y = 216;
	int32_t desc_lbl_pos_x = 0;
	int32_t desc_lbl_width = 340;
	int32_t desc_lbl_height = 340;
	int32_t desc_lbl_angle_start = 270;
	int32_t desc_lbl_span = 180;
	lv_arclabel_dir_t desc_lbl_direction = LV_ARCLABEL_DIR_COUNTER_CLOCKWISE;
	int8_t desc_lbl_letter_spacing = 4;
	const int32_t desc_lbl_radius = 240;
	if (prv_num_gauges == 2)
	{
		desc_lbl_pos_y = 0;
		desc_lbl_width = 340;
		desc_lbl_pos_x = -220 + (220 * 2 * gauge_idx);	//-216 if first gauge, 216 if second gauge.
		desc_lbl_angle_start = 180 * gauge_idx;			//0 if first gauge, 180 if second gauge.
		desc_lbl_height = 340;
	}
	else if (prv_num_gauges == 3)
	{
		desc_lbl_angle_start = (120 * gauge_idx) + 90;
		desc_lbl_direction = LV_ARCLABEL_DIR_CLOCKWISE;
		desc_lbl_pos_x = 0;
		desc_lbl_pos_y = -220;
		switch (gauge_idx)
		{
		case 0:
			break;
		case 1:
			desc_lbl_pos_x = 190;
			desc_lbl_pos_y = 110;
			desc_lbl_height = 400;
			desc_lbl_width = 400;
			desc_lbl_direction = LV_ARCLABEL_DIR_COUNTER_CLOCKWISE;
			break;
		case 2:
			desc_lbl_pos_x = -190;
			desc_lbl_pos_y = 110;
			desc_lbl_height = 400;
			desc_lbl_width = 400;
			desc_lbl_direction = LV_ARCLABEL_DIR_COUNTER_CLOCKWISE;
			break;
		}
	}
	else if (prv_num_gauges == 4)
	{
		desc_lbl_letter_spacing = 0;
		desc_lbl_width = 300;
		desc_lbl_height = 300;
		desc_lbl_pos_x = -155;
		desc_lbl_pos_y = -155;
		switch (gauge_idx)
		{
		case 0:
			desc_lbl_angle_start = 45;
			desc_lbl_direction = LV_ARCLABEL_DIR_CLOCKWISE;
			break;
		case 1:
			desc_lbl_pos_x *= -1;
			desc_lbl_angle_start = 135;
			desc_lbl_direction = LV_ARCLABEL_DIR_CLOCKWISE;
			break;
		case 2:
			desc_lbl_pos_y *= -1;
			desc_lbl_angle_start = -45;
			break;
		case 3:
			desc_lbl_pos_x *= -1;
			desc_lbl_pos_y *= -1;
			desc_lbl_angle_start = -135;
			break;
		}
	}

	lv_obj_set_size(_gauge_info_lbl[gauge_idx], desc_lbl_width, desc_lbl_height);
	lv_obj_align(_gauge_info_lbl[gauge_idx], LV_ALIGN_CENTER, desc_lbl_pos_x, desc_lbl_pos_y);
	lv_obj_set_style_text_letter_space(_gauge_info_lbl[gauge_idx], desc_lbl_letter_spacing, LV_PART_MAIN);
	lv_obj_set_style_text_color(_gauge_info_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_arclabel_set_text(_gauge_info_lbl[gauge_idx], primary_lbl);
	float offset_y = sin((float)((float)desc_lbl_angle_start * 3.14 / 180.0));
	float offset_x = cos((float)((float)desc_lbl_angle_start * 3.14 / 180.0));
	lv_arclabel_set_center_offset_y(_gauge_info_lbl[gauge_idx], desc_lbl_radius * offset_y);
	lv_arclabel_set_center_offset_x(_gauge_info_lbl[gauge_idx], desc_lbl_radius * offset_x);
	lv_arclabel_set_angle_start(_gauge_info_lbl[gauge_idx], desc_lbl_angle_start);
	lv_arclabel_set_radius(_gauge_info_lbl[gauge_idx], desc_lbl_radius);
	lv_arclabel_set_text_vertical_align(_gauge_info_lbl[gauge_idx], LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_text_horizontal_align(_gauge_info_lbl[gauge_idx], LV_ARCLABEL_TEXT_ALIGN_CENTER);
	lv_arclabel_set_dir(_gauge_info_lbl[gauge_idx], desc_lbl_direction);
	lv_obj_set_style_text_font(_gauge_info_lbl[gauge_idx], &lv_font_montserrat_24, LV_PART_MAIN);
	lv_obj_move_foreground(_gauge_info_lbl[gauge_idx]);
	/* For debugging. */
	//lv_obj_set_style_border_color(_gauge_info_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	//lv_obj_set_style_border_width(_gauge_info_lbl[gauge_idx], 2, LV_PART_MAIN);
	//lv_obj_set_style_border_opa(_gauge_info_lbl[gauge_idx], 255, LV_PART_MAIN);

	/* Make the label that displays the units. */
	gauge_units_lbl[gauge_idx] = lv_label_create(_gauge_scr);
	int32_t units_lbl_pos_y = data_lbl_pos_y + 30;
	int32_t units_lbl_pos_x = data_lbl_pos_x;

	lv_label_set_text(gauge_units_lbl[gauge_idx], secondary_lbl);
	lv_obj_set_style_text_font(gauge_units_lbl[gauge_idx], &lv_font_montserrat_20, LV_PART_MAIN);
	lv_obj_set_style_text_color(gauge_units_lbl[gauge_idx], UI_COLOR_WHITE, LV_PART_MAIN);
	lv_obj_set_style_text_align(gauge_units_lbl[gauge_idx], LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
	lv_obj_align(gauge_units_lbl[gauge_idx], LV_ALIGN_CENTER, units_lbl_pos_x, units_lbl_pos_y);

	/* Do this if were on the last gauge to be loaded in. */
	if (gauge_idx == prv_num_gauges - 1)
	{
		/* Cicle in the middle to cover up the needle line. */
		lv_obj_t* circle = lv_obj_create(_gauge_scr);
		lv_obj_set_size(circle, 250, 250);
		lv_obj_center(circle);
		lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
		lv_obj_set_style_bg_color(circle, UI_COLOR_BLACK, 0);
		lv_obj_set_style_bg_opa(circle, LV_OPA_COVER, 0);
		lv_obj_set_style_border_width(circle, 0, LV_PART_MAIN);
		/* Move all the labels in front. */
		for (uint8_t x = 0; x < prv_num_gauges; x++)
		{
			lv_obj_move_foreground(_gauge_info_lbl[x]);
			lv_obj_move_foreground(_gauge_data_lbl[x]);
			lv_obj_move_foreground(gauge_units_lbl[x]);
		}

		/* Draw a line or 2 to divide the gauges. */
		if (prv_num_gauges == 2 || prv_num_gauges == 4)
		{

			lv_obj_t* divider_line = lv_obj_create(_gauge_scr);
			lv_obj_set_size(divider_line, 7, 400);
			lv_obj_set_style_bg_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_set_style_border_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_center(divider_line);
		}
		if (prv_num_gauges == 4)
		{

			lv_obj_t* divider_line = lv_obj_create(_gauge_scr);
			lv_obj_set_size(divider_line, 400, 7);
			lv_obj_set_style_bg_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_set_style_border_color(divider_line, UI_COLOR_GRAY, LV_PART_MAIN);
			lv_obj_center(divider_line);
		}
		if (prv_num_gauges == 3)
		{
			/*Create an array for the points of the line*/
			static lv_point_precise_t line_points1[] = { {0, 200}, {0, 0} };
			static lv_point_precise_t line_points2[] = { {0, 0}, {173, 100}, {346, 0} };

			/*Create style*/
			static lv_style_t style_line;
			lv_style_init(&style_line);
			lv_style_set_line_width(&style_line, 7);
			lv_style_set_line_color(&style_line, UI_COLOR_GRAY);
			lv_style_set_line_rounded(&style_line, true);

			/*Create a line and apply the new style*/
			lv_obj_t* line1; 
			lv_obj_t* line2;
			line1 = lv_line_create(_gauge_scr);
			line2 = lv_line_create(_gauge_scr);
			//lv_obj_set_size(line1, 400, 400);
			//lv_obj_set_size(line2, 400, 400);
			lv_line_set_points(line1, line_points1, 2);     /*Set the points*/
			lv_line_set_points(line2, line_points2, 3);     /*Set the points*/
			lv_obj_add_style(line1, &style_line, 0);
			lv_obj_add_style(line2, &style_line, 0);
			lv_obj_align(line1, LV_ALIGN_CENTER, 0, 100);
			lv_obj_align(line2, LV_ALIGN_CENTER, 0, -50);
			lv_obj_move_foreground(line1);
			lv_obj_move_foreground(line2);
		}
	}

	/* Apply the event callback to all the children of _gauge_scr so
	when anything on the screen is pressed it will fire the event and we can
	close the gauge screen. */
	lv_obj_add_event_cb(_gauge_scr, prv_gauge_pressed_hanlder, LV_EVENT_SINGLE_CLICKED, NULL);
	lv_obj_add_event_cb(_gauge_scr, prv_gauge_pressed_hanlder, LV_EVENT_LONG_PRESSED, NULL);
	for (uint32_t child = 0;; child++)
	{
		lv_obj_t* obj = lv_obj_get_child(_gauge_scr, child);
		if (obj == NULL)
		{
			break;
		}
		lv_obj_add_event_cb(obj, prv_gauge_pressed_hanlder, LV_EVENT_SINGLE_CLICKED, NULL);
		lv_obj_add_event_cb(obj, prv_gauge_pressed_hanlder, LV_EVENT_LONG_PRESSED, NULL);
	}
	

	if (ui_helpers_is_demo_mode())
	{
		ui_helpers_create_gauge_animation(&_gauge_demo_animation, _gauge[gauge_idx], &_gauge_anim_map, 2500, min_val, max_val + 1);
	}
}

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
void ui_gauges_load()
{
	if (prv_is_init == false)
	{
		ui_gauges_init();
	}
	lv_scr_load(prv_main_scr);
	lv_obj_remove_event(prv_main_scr, 0);
}

void ui_gauges_init()
{
	if (prv_is_init)
	{
		return;	//Already created all the object, dont need to again.
	}
	/*MAIN SCREEN.*/
	prv_main_scr = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(prv_main_scr, UI_COLOR_BLACK, LV_STATE_DEFAULT);
	lv_obj_set_layout(prv_main_scr, LV_LAYOUT_FLEX);
	lv_obj_set_flex_flow(prv_main_scr, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(prv_main_scr, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY);
	lv_obj_set_style_pad_top(prv_main_scr, 70, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_bottom(prv_main_scr, 70, LV_STATE_DEFAULT);
	lv_obj_set_scroll_snap_x(prv_main_scr, LV_SCROLL_SNAP_CENTER);
	lv_obj_set_scroll_dir(prv_main_scr, LV_DIR_HOR);
	lv_obj_set_scrollbar_mode(prv_main_scr, LV_SCROLLBAR_MODE_OFF);

	/*CHECKBOXES CONTAINER. (page 1)*/
	prv_gauge_select_btn_container = lv_obj_create(prv_main_scr);
	lv_obj_set_size(prv_gauge_select_btn_container, 460, 480);
	lv_obj_set_style_pad_top(prv_gauge_select_btn_container, 55, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_bottom(prv_gauge_select_btn_container, 100, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_right(prv_gauge_select_btn_container, 40, LV_STATE_DEFAULT);
	lv_obj_set_style_pad_left(prv_gauge_select_btn_container, 40, LV_STATE_DEFAULT);
	lv_obj_set_style_bg_color(prv_gauge_select_btn_container, UI_COLOR_BLACK, LV_STATE_DEFAULT);
	lv_obj_set_style_border_width(prv_gauge_select_btn_container, 0, LV_STATE_DEFAULT);
	lv_obj_set_layout(prv_gauge_select_btn_container, LV_LAYOUT_FLEX);
	lv_obj_set_flex_flow(prv_gauge_select_btn_container, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_gauge_select_btn_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_SPACE_EVENLY);
	lv_obj_set_scroll_dir(prv_gauge_select_btn_container, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(prv_gauge_select_btn_container, LV_SCROLLBAR_MODE_OFF);

	/*OPTIONS BUTTON CONTAINER. (page 2)*/
	prv_options_btn_container = lv_obj_create(prv_main_scr);
	lv_obj_set_size(prv_options_btn_container, 400, 480);
	lv_obj_set_style_bg_color(prv_options_btn_container, UI_COLOR_BLACK, LV_STATE_DEFAULT);
	lv_obj_set_style_border_width(prv_options_btn_container, 0, LV_STATE_DEFAULT);
	lv_obj_set_layout(prv_options_btn_container, LV_LAYOUT_FLEX);
	lv_obj_set_flex_flow(prv_options_btn_container, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_options_btn_container, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY);
	lv_obj_set_scroll_dir(prv_options_btn_container, LV_DIR_VER);

	/*GRAPH AND FILE MANAGEMENT CONTAINER. (page 3).*/
	prv_graph_container = lv_obj_create(prv_main_scr);

	/* HEADER LOGO. */
	lv_obj_t* logo_container = lv_obj_create(prv_gauge_select_btn_container);
	lv_obj_clear_flag(logo_container, LV_OBJ_FLAG_SCROLLABLE);
	lv_obj_set_scrollbar_mode(logo_container, LV_SCROLLBAR_MODE_OFF);
	lv_obj_set_size(logo_container, lv_pct(100), cangauge_logo_header.header.h);
	lv_obj_set_style_bg_opa(logo_container, 0, LV_STATE_DEFAULT);
	lv_obj_set_style_border_width(logo_container, 0, LV_STATE_DEFAULT);
	/*lv_obj_t* logo = lv_image_create(logo_container);
	lv_image_set_src(logo, &cangauge_logo_header);
	lv_obj_center(logo);
*/
	lv_obj_t* logo_text = lv_label_create(logo_container);
	lv_obj_center(logo_text);
	lv_label_set_text(logo_text, "CANgauge");
	lv_obj_set_style_text_align(logo_text, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_style_text_color(logo_text, UI_COLOR_WHITE, 0);
	lv_obj_set_style_text_font(logo_text, &museo_moderno_black_24, 0);

	/* REFRESH BUTTON. */
	prv_refresh_btn = ui_helpers_create_btn_with_text(prv_gauge_select_btn_container, "Refresh", LV_FONT_DEFAULT);
	lv_obj_set_style_bg_color(prv_refresh_btn, UI_COLOR_BLACK, 0);
	lv_obj_set_style_bg_color(prv_refresh_btn, UI_COLOR_DARK_GRAY, LV_STATE_PRESSED);
	lv_obj_set_style_border_color(prv_refresh_btn, UI_COLOR_DARK_GRAY, 0);
	lv_obj_set_style_border_width(prv_refresh_btn, 2, 0);
	lv_obj_set_style_radius(prv_refresh_btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_width(prv_refresh_btn, lv_pct(100));

	/* VIEW BUTTON. */
	prv_view_btn = ui_helpers_create_btn_with_text(prv_gauge_select_btn_container, "View", LV_FONT_DEFAULT);
	lv_obj_set_style_bg_color(prv_view_btn, UI_COLOR_BLACK, 0);
	lv_obj_set_style_bg_color(prv_view_btn, UI_COLOR_DARK_GRAY, LV_STATE_PRESSED);
	lv_obj_set_style_border_color(prv_view_btn, UI_COLOR_DARK_GRAY, 0);
	lv_obj_set_style_border_width(prv_view_btn, 2, 0);
	lv_obj_set_style_radius(prv_view_btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_width(prv_view_btn, lv_pct(100));

	/* CLEAR BUTTON. */
	prv_clear_btn = ui_helpers_create_btn_with_text(prv_gauge_select_btn_container, "Clear", LV_FONT_DEFAULT);
	lv_obj_set_style_bg_color(prv_clear_btn, UI_COLOR_BLACK, 0);
	lv_obj_set_style_bg_color(prv_clear_btn, UI_COLOR_DARK_GRAY, LV_STATE_PRESSED);
	lv_obj_set_style_border_color(prv_clear_btn, UI_COLOR_DARK_GRAY, 0);
	lv_obj_set_style_border_width(prv_clear_btn, 2, 0);
	lv_obj_set_style_radius(prv_clear_btn, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_width(prv_clear_btn, lv_pct(100));
	lv_obj_add_event_cb(prv_clear_btn, prv_clear_all_checkboxes, LV_EVENT_SINGLE_CLICKED, NULL);

	/* GAUGE SCREEN. */
	_gauge_scr = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(_gauge_scr, UI_COLOR_BLACK, LV_PART_MAIN);

	/*Bind the controls and event function handlers.*/
	lv_obj_add_event(prv_main_scr, _scr_load_handler, LV_EVENT_SCREEN_LOAD_START, NULL);

	prv_is_init = true;



}

void ui_gauges_delete()
{
	prv_clear_all_checkboxes();
	lv_obj_delete_async(prv_main_scr);
	prv_is_init = false;

}

void ui_gauges_set_gauge_value(float val, uint8_t idx)
{
	if (_gauge[idx] == NULL)
	{
		return;
	}
	float mapped_val = (val - prv_gauge_min[idx]) * (PRV_HIDDEN_GAUGE_TOTAL_TICKS - 0) / (prv_gauge_max[idx] - prv_gauge_min[idx]) + 0;
	lv_scale_set_line_needle_value(_gauge[idx], _gauge_needle[idx], 200, (int32_t)roundf(mapped_val));
	if (val < 10)
	{
		lv_label_set_text_fmt(_gauge_data_lbl[idx], "%.2f", val);
		return;
	}
	if (val < 100)
	{
		lv_label_set_text_fmt(_gauge_data_lbl[idx], "%.1f", val);
		return;
	}
	lv_label_set_text_fmt(_gauge_data_lbl[idx], "%.0f", val);
	return;
}

void ui_gauges_create_gauge_checkbox(const char* name)
{
	lv_obj_t* checkbox = ui_helpers_create_checkbox_with_text(prv_gauge_select_btn_container, name, LV_FONT_DEFAULT);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_SINGLE_CLICKED, prv_gauge_select_checkboxes);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_DOUBLE_CLICKED, NULL);
	lv_obj_add_event(checkbox, prv_gauge_select_checkbox_handler, LV_EVENT_LONG_PRESSED, prv_gauge_select_checkboxes);
	lv_obj_move_foreground(prv_refresh_btn);
	lv_obj_move_foreground(prv_view_btn);
	lv_obj_move_foreground(prv_clear_btn);
}

void ui_gauges_set_number_of_gauges(uint8_t num_gauges)
{
	prv_num_gauges = num_gauges;
}

void ui_gauges_create_gauge(const char* name, const char* units, int32_t min, int32_t max, uint8_t gauge_idx)
{
	_load_gauge(min, max, name, units, gauge_idx);
}

void ui_gauges_set_gauge_single_clicked_cb(void (*func)(lv_event_t* e))
{
	prv_gauge_single_clicked_cb = func;
}

void ui_gauges_set_gauge_long_pressed_cb(void (*func)(lv_event_t* e))
{
	prv_gauge_long_pressed_cb = func;
}

void ui_gauges_set_scr_load_cb(lv_event_cb_t func)
{
	_scr_load_cb = func;
}

void ui_load_gauge_screen()
{
	lv_screen_load(_gauge_scr);
}

void ui_delete_gauge_select_checkboxes()
{
	lv_obj_clean(prv_gauge_select_btn_container);
}

lv_obj_t* ui_gauges_get_options_container_obj()
{
	return prv_options_btn_container;
}

lv_obj_t* ui_gauges_get_graph_container_obj()
{
	return prv_graph_container;
}

void ui_gauges_set_view_btn_cb(lv_event_cb_t func) 
{ 
	prv_view_gauges_event_cb = func;	
	lv_obj_add_event_cb(prv_view_btn, func, LV_EVENT_SINGLE_CLICKED, prv_gauge_select_checkboxes);
}

void ui_add_refresh_btn_event_cb(lv_event_cb_t func) 
{ 
	lv_obj_add_event_cb(prv_refresh_btn, func, LV_EVENT_SINGLE_CLICKED, NULL);
}
