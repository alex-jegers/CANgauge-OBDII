/**
 * @file settings_screen.c
 * @brief CANgauge settings screen (LVGL v9, 480x480 round LCD, 228 ppi).
 *
 * Layout: one vertically scrolling column centred on the round display.
 * Rows fade out as they approach the curved top/bottom edge so nothing
 * looks clipped by the bezel. Sections: Display, Units, Data Logging, Tools.
 */

/**********     INCLUDES        **********/
#include "ui_helpers/ui_helpers.h"
#include "ui_helpers/fonts/cg_fonts.h"
#include <stdio.h>
#include <stdlib.h>
#include "ui_settings_screen.h"
#include "ui_styles.h"

#if defined(__has_include)
#if __has_include("version.h")
#include "version.h"
#endif
#endif

/**********		DEFINES		**********/
#define PRV_SCR_SIZE            480
#define PRV_ROW_W               352     /* Fits inside the circle for |y - centre| < ~165 px. */
#define PRV_CTRL_W              148     /* Dropdown / text box width. */
#define PRV_ROW_H               60
#define PRV_PAD_TOP             44
#define PRV_PAD_BOTTOM          150     /* Lets the last row scroll up to the centre. */
#define PRV_KB_ROW_TARGET_Y     150     /* Where the log period row sits while the number pad is open. */

#define PRV_FONT_TITLE          (&museo_moderno_black_24)
#define PRV_FONT_SECTION        (&lv_font_montserrat_18)
#define PRV_FONT_LABEL          (&lv_font_montserrat_20)
#define PRV_FONT_CTRL           (&lv_font_montserrat_20)
#define PRV_FONT_SMALL          (&lv_font_montserrat_16)

#define PRV_TEXT_DIM_OPA        LV_OPA_60		//Opacity of the label that says the brightness percentage.

/**********		STATIC VARIABLES		**********/
static const ui_settings_screen_cb_t* prv_cbs = NULL;		//Structure that holds the function call-backs of the UI elements.

static lv_obj_t* prv_scr = NULL;
static lv_obj_t* prv_list = NULL;
static lv_obj_t* prv_brightness_slider = NULL;
static lv_obj_t* prv_brightness_value_lbl = NULL;
static lv_obj_t* prv_unit_dd[SETTINGS_UNIT_COUNT] = { NULL };
static lv_obj_t* prv_log_ta = NULL;
static lv_obj_t* prv_log_row = NULL;
static uint32_t  prv_log_period_ms = 100;
static bool      prv_number_pad_open = false;

static lv_style_t prv_style_row;
static lv_style_t prv_style_ctrl;
static lv_style_t prv_style_ctrl_pressed;
static lv_style_t prv_style_ctrl_focused;
static lv_style_t prv_style_dd_list;
static lv_style_t prv_style_dd_list_sel;
static bool       prv_styles_ready = false;

static const char* const prv_unit_titles[SETTINGS_UNIT_COUNT] = {
	"Pressure", "Temperature", "Speed", "Torque"
};
static const char* const prv_unit_options[SETTINGS_UNIT_COUNT] = {
	"PSI\nkPa\nbar",
	"\xC2\xB0" "F\n" "\xC2\xB0" "C",        /* degree sign is in the built-in Montserrat fonts */
	"mph\nkph",
	"ft-lbs\nNm",
};

/**********		STATIC FUNCTION DECLRATIONS		**********/
static void prv_init_styles(void);
static lv_obj_t* prv_create_section_header(lv_obj_t* parent, const char* text);
static lv_obj_t* prv_create_row(lv_obj_t* parent, const char* text);
static void prv_create_header(lv_obj_t* parent);
static void prv_create_brightness(lv_obj_t* parent);
static void prv_create_units(lv_obj_t* parent);
static void prv_create_logging(lv_obj_t* parent);
static void prv_create_tools(lv_obj_t* parent);
static lv_obj_t* prv_create_action_btn(lv_obj_t* parent, const char* text, bool danger);
static void prv_style_msgbox(lv_obj_t* msgbox);
static void prv_confirm(const char* text, const char* confirm_text, lv_event_cb_t confirm_cb);
static void prv_set_log_text(uint32_t ms);
static void prv_open_number_pad(void);
static void prv_close_number_pad(void);
static void prv_msgbox_delete_cb(lv_event_t* e);

static void prv_scr_delete_cb(lv_event_t* e);
static void prv_brightness_cb(lv_event_t* e);
static void prv_unit_cb(lv_event_t* e);
static void prv_log_ta_cb(lv_event_t* e);
static void prv_number_pad_close_async(void* unused);
static void prv_data_transfer_cb(lv_event_t* e);
static void prv_calibrate_cb(lv_event_t* e);
static void prv_firmware_cb(lv_event_t* e);
static void prv_restore_cb(lv_event_t* e);
static void prv_calibrate_confirm_cb(lv_event_t* e);
static void prv_firmware_confirm_cb(lv_event_t* e);
static void prv_restore_confirm_cb(lv_event_t* e);

/**********		STATIC FUNCTION DEFINITIONS		**********/
static void prv_init_styles(void)
{
	if (prv_styles_ready)
	{
		return;
	}
	prv_styles_ready = true;

	/* Setting row: transparent, hairline divider underneath. */
	lv_style_init(&prv_style_row);
	lv_style_set_bg_opa(&prv_style_row, LV_OPA_TRANSP);
	lv_style_set_border_width(&prv_style_row, 1);
	lv_style_set_border_side(&prv_style_row, LV_BORDER_SIDE_BOTTOM);
	lv_style_set_border_color(&prv_style_row, UI_COLOR_DARK_GRAY);
	lv_style_set_radius(&prv_style_row, 0);
	lv_style_set_pad_all(&prv_style_row, 0);
	lv_style_set_pad_left(&prv_style_row, 6);
	lv_style_set_width(&prv_style_row, PRV_ROW_W);
	lv_style_set_height(&prv_style_row, PRV_ROW_H);

	/* Pill shaped input controls (dropdowns, text box). */
	lv_style_init(&prv_style_ctrl);
	lv_style_set_bg_color(&prv_style_ctrl, UI_COLOR_DARK_GRAY);
	lv_style_set_bg_opa(&prv_style_ctrl, LV_OPA_COVER);
	lv_style_set_border_width(&prv_style_ctrl, 2);
	lv_style_set_border_color(&prv_style_ctrl, UI_COLOR_DARK_GRAY);
	lv_style_set_radius(&prv_style_ctrl, LV_RADIUS_CIRCLE);
	lv_style_set_text_color(&prv_style_ctrl, UI_COLOR_WHITE);
	lv_style_set_text_font(&prv_style_ctrl, PRV_FONT_CTRL);
	lv_style_set_pad_left(&prv_style_ctrl, 18);
	lv_style_set_pad_right(&prv_style_ctrl, 16);
	lv_style_set_pad_top(&prv_style_ctrl, 10);
	lv_style_set_pad_bottom(&prv_style_ctrl, 10);
	lv_style_set_shadow_width(&prv_style_ctrl, 0);
	lv_style_set_outline_width(&prv_style_ctrl, 0);
	lv_style_set_width(&prv_style_ctrl, PRV_CTRL_W);

	lv_style_init(&prv_style_ctrl_pressed);
	lv_style_set_bg_color(&prv_style_ctrl_pressed, UI_COLOR_GRAY);
	lv_style_set_border_color(&prv_style_ctrl_pressed, UI_COLOR_GRAY);

	lv_style_init(&prv_style_ctrl_focused);
	lv_style_set_border_color(&prv_style_ctrl_focused, UI_COLOR_RED);

	/* Dropdown pop-up list. */
	lv_style_init(&prv_style_dd_list);
	lv_style_set_bg_color(&prv_style_dd_list, UI_COLOR_DARK_GRAY);
	lv_style_set_bg_opa(&prv_style_dd_list, LV_OPA_COVER);
	lv_style_set_border_width(&prv_style_dd_list, 2);
	lv_style_set_border_color(&prv_style_dd_list, UI_COLOR_GRAY);
	lv_style_set_radius(&prv_style_dd_list, 20);
	lv_style_set_text_color(&prv_style_dd_list, UI_COLOR_WHITE);
	lv_style_set_text_font(&prv_style_dd_list, PRV_FONT_CTRL);
	lv_style_set_text_line_space(&prv_style_dd_list, 22);    /* Tall, finger friendly options. */
	lv_style_set_pad_all(&prv_style_dd_list, 14);
	lv_style_set_pad_left(&prv_style_dd_list, 18);
	lv_style_set_shadow_width(&prv_style_dd_list, 0);
	lv_style_set_clip_corner(&prv_style_dd_list, true);

	lv_style_init(&prv_style_dd_list_sel);
	lv_style_set_bg_color(&prv_style_dd_list_sel, UI_COLOR_RED);
	lv_style_set_bg_opa(&prv_style_dd_list_sel, LV_OPA_COVER);
	lv_style_set_text_color(&prv_style_dd_list_sel, UI_COLOR_WHITE);
}

static lv_obj_t* prv_create_section_header(lv_obj_t* parent, const char* text)
{
	lv_obj_t* lbl = lv_label_create(parent);
	lv_label_set_text(lbl, text);
	lv_obj_set_width(lbl, PRV_ROW_W);
	lv_obj_set_style_text_font(lbl, PRV_FONT_SECTION, 0);
	lv_obj_set_style_text_color(lbl, UI_COLOR_RED, 0);
	lv_obj_set_style_text_letter_space(lbl, 2, 0);
	lv_obj_set_style_pad_left(lbl, 6, 0);
	lv_obj_set_style_pad_top(lbl, 22, 0);
	lv_obj_set_style_pad_bottom(lbl, 2, 0);
	return lbl;
}

/** Row with a title on the left. Controls are added by the caller (aligned right). */
static lv_obj_t* prv_create_row(lv_obj_t* parent, const char* text)
{
	lv_obj_t* row = lv_obj_create(parent);
	lv_obj_remove_style_all(row);
	lv_obj_add_style(row, &prv_style_row, 0);
	lv_obj_set_scrollable(row, false);
	lv_obj_set_clickable(row, false);
	lv_obj_set_event_bubble(row, true);

	lv_obj_t* lbl = lv_label_create(row);
	lv_label_set_text(lbl, text);
	lv_obj_set_style_text_font(lbl, PRV_FONT_LABEL, 0);
	lv_obj_set_style_text_color(lbl, UI_COLOR_WHITE, 0);
	lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
	return row;
}

static void prv_create_header(lv_obj_t* parent)
{
	lv_obj_t* title = lv_label_create(parent);
	lv_label_set_text(title, "Settings");
	lv_obj_set_style_text_font(title, PRV_FONT_TITLE, 0);
	lv_obj_set_style_text_color(title, UI_COLOR_WHITE, 0);

	/* Small red accent bar under the title. */
	lv_obj_t* bar = lv_obj_create(parent);
	lv_obj_remove_style_all(bar);
	lv_obj_set_size(bar, 32, 4);
	lv_obj_set_style_radius(bar, 2, 0);
	lv_obj_set_style_bg_color(bar, UI_COLOR_RED, 0);
	lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
	lv_obj_set_style_margin_top(bar, 6, 0);
}

static void prv_create_brightness(lv_obj_t* parent)
{
	prv_create_section_header(parent, "DISPLAY");

	lv_obj_t* row = prv_create_row(parent, "Brightness");
	lv_obj_set_height(row, 96);
	lv_obj_align(lv_obj_get_child(row, 0), LV_ALIGN_TOP_LEFT, 0, 10);

	prv_brightness_value_lbl = lv_label_create(row);
	lv_obj_set_style_text_font(prv_brightness_value_lbl, PRV_FONT_LABEL, 0);
	lv_obj_set_style_text_color(prv_brightness_value_lbl, UI_COLOR_WHITE, 0);
	lv_obj_set_style_text_opa(prv_brightness_value_lbl, PRV_TEXT_DIM_OPA, 0);
	lv_obj_align(prv_brightness_value_lbl, LV_ALIGN_TOP_RIGHT, -8, 10);

	lv_obj_t* slider = lv_slider_create(row);
	prv_brightness_slider = slider;
	lv_slider_set_range(slider, SETTINGS_BRIGHTNESS_MIN, SETTINGS_BRIGHTNESS_MAX);
	lv_obj_set_size(slider, PRV_ROW_W - 40, 10);
	lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, -3, -22);
	lv_obj_set_ext_click_area(slider, 22);

	/* Track */
	lv_obj_set_style_bg_color(slider, UI_COLOR_DARK_GRAY, LV_PART_MAIN);
	lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_MAIN);
	lv_obj_set_style_outline_width(slider, 0, LV_PART_MAIN | LV_STATE_FOCUS_KEY);
	/* Filled part */
	lv_obj_set_style_bg_color(slider, UI_COLOR_RED, LV_PART_INDICATOR);
	lv_obj_set_style_radius(slider, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
	/* Knob: white dot with a red ring */
	lv_obj_set_style_bg_color(slider, UI_COLOR_WHITE, LV_PART_KNOB);
	lv_obj_set_style_border_color(slider, UI_COLOR_RED, LV_PART_KNOB);
	lv_obj_set_style_border_width(slider, 4, LV_PART_KNOB);
	lv_obj_set_style_pad_all(slider, 9, LV_PART_KNOB);
	lv_obj_set_style_shadow_width(slider, 0, LV_PART_KNOB);
	lv_obj_set_style_transform_width(slider, 4, LV_PART_KNOB | LV_STATE_PRESSED);
	lv_obj_set_style_transform_height(slider, 4, LV_PART_KNOB | LV_STATE_PRESSED);

	lv_obj_add_event_cb(slider, prv_brightness_cb, LV_EVENT_VALUE_CHANGED, NULL);
	lv_obj_add_event_cb(slider, prv_brightness_cb, LV_EVENT_RELEASED, NULL);
}

static void prv_create_units(lv_obj_t* parent)
{
	prv_create_section_header(parent, "UNITS");

	for (uint32_t i = 0; i < SETTINGS_UNIT_COUNT; i++)
	{
		lv_obj_t* row = prv_create_row(parent, prv_unit_titles[i]);

		lv_obj_t* dd = lv_dropdown_create(row);
		prv_unit_dd[i] = dd;
		lv_dropdown_set_options_static(dd, prv_unit_options[i]);
		lv_dropdown_set_symbol(dd, LV_SYMBOL_DOWN);
		lv_obj_add_style(dd, &prv_style_ctrl, 0);
		lv_obj_add_style(dd, &prv_style_ctrl_pressed, LV_STATE_PRESSED);
		lv_obj_add_style(dd, &prv_style_ctrl_focused, LV_STATE_CHECKED);   /* CHECKED == list open */
		lv_obj_set_style_text_font(dd, PRV_FONT_SMALL, LV_PART_INDICATOR);
		lv_obj_set_style_text_opa(dd, PRV_TEXT_DIM_OPA, LV_PART_INDICATOR);
		lv_obj_align(dd, LV_ALIGN_RIGHT_MID, 0, 0);

		lv_obj_t* list = lv_dropdown_get_list(dd);
		lv_obj_add_style(list, &prv_style_dd_list, 0);
		lv_obj_add_style(list, &prv_style_dd_list_sel, LV_PART_SELECTED | LV_STATE_CHECKED);
		lv_obj_add_style(list, &prv_style_dd_list_sel, LV_PART_SELECTED | LV_STATE_PRESSED);
		lv_obj_set_style_bg_color(list, UI_COLOR_GRAY, LV_PART_SELECTED | LV_STATE_PRESSED);

		lv_obj_add_event_cb(dd, prv_unit_cb, LV_EVENT_VALUE_CHANGED, (void*)(uintptr_t)i);
	}
}

static void prv_create_logging(lv_obj_t* parent)
{
	prv_create_section_header(parent, "DATA LOGGING");

	lv_obj_t* row = prv_create_row(parent, "Log period");
	prv_log_row = row;

	lv_obj_t* ta = lv_textarea_create(row);
	prv_log_ta = ta;
	lv_textarea_set_one_line(ta, true);
	lv_textarea_set_accepted_chars(ta, "0123456789");
	lv_textarea_set_max_length(ta, SETTINGS_LOG_PERIOD_MAX_DIGITS);
	lv_obj_add_style(ta, &prv_style_ctrl, 0);
	lv_obj_add_style(ta, &prv_style_ctrl_focused, LV_STATE_FOCUSED);
	lv_obj_set_style_pad_right(ta, 48, 0);   /* room for the "ms" suffix drawn on top */
	lv_obj_set_scroll_on_focus(ta, false);
	lv_obj_set_scrollbar_mode(ta, LV_SCROLLBAR_MODE_OFF);
	/* Red cursor */
	lv_obj_set_style_border_color(ta, UI_COLOR_RED, LV_PART_CURSOR | LV_STATE_FOCUSED);
	lv_obj_set_style_border_width(ta, 2, LV_PART_CURSOR | LV_STATE_FOCUSED);
	lv_obj_align(ta, LV_ALIGN_RIGHT_MID, 0, 0);

	/* "ms" suffix sits inside the right end of the pill (text area is right-aligned in the row). */
	lv_obj_t* unit = lv_label_create(row);
	lv_label_set_text(unit, "ms");
	lv_obj_set_style_text_font(unit, PRV_FONT_SMALL, 0);
	lv_obj_set_style_text_color(unit, UI_COLOR_WHITE, 0);
	lv_obj_set_style_text_opa(unit, PRV_TEXT_DIM_OPA, 0);
	lv_obj_set_clickable(unit, false);
	lv_obj_align(unit, LV_ALIGN_RIGHT_MID, -20, 0);

	lv_obj_add_event_cb(ta, prv_log_ta_cb, LV_EVENT_ALL, NULL);
}

static lv_obj_t* prv_create_action_btn(lv_obj_t* parent, const char* text, bool danger)
{
	lv_obj_t* btn = ui_helpers_create_btn_with_text(parent, text, PRV_FONT_LABEL);
	lv_obj_set_width(btn, PRV_ROW_W);
	lv_obj_set_style_margin_top(btn, 12, 0);
	lv_obj_set_style_bg_color(btn, UI_COLOR_DARK_GRAY, LV_STATE_PRESSED);
	lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);

	if (danger)
	{
		lv_obj_t* lbl = lv_obj_get_child(btn, 0);
		lv_obj_set_style_border_color(btn, UI_COLOR_RED, 0);
		lv_obj_set_style_text_color(lbl, UI_COLOR_RED, 0);
		lv_obj_set_style_bg_color(btn, UI_COLOR_DARK_RED, LV_STATE_PRESSED);
	}
	return btn;
}

static void prv_create_tools(lv_obj_t* parent)
{
	lv_obj_t* hdr = prv_create_section_header(parent, "TOOLS");
	lv_obj_set_style_pad_bottom(hdr, 0, 0);

	lv_obj_t* btn;
	btn = prv_create_action_btn(parent, LV_SYMBOL_USB "   Data Transfer", false);
	lv_obj_add_event_cb(btn, prv_data_transfer_cb, LV_EVENT_CLICKED, NULL);

	btn = prv_create_action_btn(parent, LV_SYMBOL_POWER "   Auto On/Off Cal", false);
	lv_obj_add_event_cb(btn, prv_calibrate_cb, LV_EVENT_CLICKED, NULL);

	btn = prv_create_action_btn(parent, LV_SYMBOL_DOWNLOAD "   Update Firmware", false);
	lv_obj_add_event_cb(btn, prv_firmware_cb, LV_EVENT_CLICKED, NULL);

	btn = prv_create_action_btn(parent, LV_SYMBOL_REFRESH "   Restore Defaults", true);
	lv_obj_set_style_margin_top(btn, 24, 0);
	lv_obj_add_event_cb(btn, prv_restore_cb, LV_EVENT_CLICKED, NULL);

#ifdef VERSION
	lv_obj_t* ver = lv_label_create(parent);
	lv_label_set_text(ver, "CANgauge " VERSION);
	lv_obj_set_style_text_font(ver, PRV_FONT_SECTION, 0);
	lv_obj_set_style_text_color(ver, UI_COLOR_WHITE, 0);
	lv_obj_set_style_text_opa(ver, LV_OPA_40, 0);
	lv_obj_set_style_margin_top(ver, 18, 0);
#endif
}

static void prv_style_msgbox(lv_obj_t* msgbox)
{
	lv_obj_set_width(msgbox, 340);
	lv_obj_center(msgbox);
	lv_obj_set_style_bg_color(msgbox, UI_COLOR_DARK_GRAY, 0);
	lv_obj_set_style_bg_opa(msgbox, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(msgbox, 2, 0);
	lv_obj_set_style_border_color(msgbox, UI_COLOR_GRAY, 0);
	lv_obj_set_style_radius(msgbox, 28, 0);
	lv_obj_set_style_shadow_width(msgbox, 40, 0);
	lv_obj_set_style_shadow_color(msgbox, UI_COLOR_TRUE_BLACK, 0);
	lv_obj_set_style_shadow_opa(msgbox, LV_OPA_COVER, 0);
	lv_obj_set_style_text_color(msgbox, UI_COLOR_WHITE, 0);
	lv_obj_set_style_text_font(msgbox, PRV_FONT_LABEL, 0);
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
			lv_obj_set_style_text_color(b, UI_COLOR_WHITE, 0);
			lv_obj_set_style_text_font(b, PRV_FONT_LABEL, 0);
		}
		/* ui_helpers colors every footer button red; make "Close" the quiet one. */
		if (cnt > 1)
		{
			lv_obj_t* close_btn = lv_obj_get_child(footer, (int32_t)cnt - 1);
			lv_obj_set_style_bg_color(close_btn, UI_COLOR_BLACK, 0);
			lv_obj_set_style_border_color(close_btn, UI_COLOR_GRAY, 0);
			lv_obj_set_style_border_width(close_btn, 2, 0);
		}
	}
}

/** Confirmation dialog built from the ui_helpers message box. */
static void prv_confirm(const char* text, const char* confirm_text, lv_event_cb_t confirm_cb)
{
	if (prv_number_pad_open)
	{
		prv_close_number_pad();
	}
	lv_obj_t* msgbox = ui_helpers_show_msgbox(text, confirm_text, confirm_cb);
	ui_helpers_add_msgbox_close_btn(msgbox, NULL);
	prv_style_msgbox(msgbox);

	/* Dim + block the screen behind the dialog until it is deleted. */
	lv_obj_t* top = lv_layer_top();
	lv_obj_set_style_bg_color(top, UI_COLOR_TRUE_BLACK, 0);
	lv_obj_set_style_bg_opa(top, LV_OPA_70, 0);
	lv_obj_set_clickable(top, true);
	lv_obj_add_event_cb(msgbox, prv_msgbox_delete_cb, LV_EVENT_DELETE, NULL);
}

static void prv_msgbox_delete_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	lv_obj_t* top = lv_layer_top();
	lv_obj_set_style_bg_opa(top, LV_OPA_TRANSP, 0);
	lv_obj_set_clickable(top, false);
}

/** Close the message box that owns the footer button that sent this event. */
static void prv_close_msgbox_from_btn(lv_event_t* e)
{
	lv_obj_t* btn = lv_event_get_target(e);
	lv_obj_t* msgbox = lv_obj_get_parent(lv_obj_get_parent(btn));
	lv_msgbox_close_async(msgbox);
}

static void prv_set_log_text(uint32_t ms)
{
	char buf[12];
	lv_snprintf(buf, sizeof(buf), "%" LV_PRIu32, ms);
	lv_textarea_set_text(prv_log_ta, buf);
}

static void prv_open_number_pad(void)
{
	lv_obj_t* kb = ui_helpers_load_number_pad();
	prv_number_pad_open = true;

	/* Match the screen: black pad, dark keys, red OK key. */
	lv_obj_set_style_bg_color(kb, UI_COLOR_BLACK, 0);
	lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(kb, 0, 0);
	lv_obj_set_style_radius(kb, 0, 0);
	lv_obj_set_style_pad_top(kb, 12, 0);
	lv_obj_set_style_pad_hor(kb, 40, 0);
	lv_obj_set_style_pad_row(kb, 8, 0);
	lv_obj_set_style_pad_column(kb, 8, 0);
	lv_obj_set_style_bg_color(kb, UI_COLOR_DARK_GRAY, LV_PART_ITEMS);
	lv_obj_set_style_bg_color(kb, UI_COLOR_GRAY, LV_PART_ITEMS | LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(kb, UI_COLOR_RED, LV_PART_ITEMS | LV_STATE_CHECKED);
	lv_obj_set_style_text_color(kb, UI_COLOR_WHITE, LV_PART_ITEMS);
	lv_obj_set_style_text_font(kb, PRV_FONT_LABEL, LV_PART_ITEMS);
	lv_obj_set_style_radius(kb, 14, LV_PART_ITEMS);
	lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
	lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);

	lv_keyboard_set_textarea(kb, prv_log_ta);
	lv_textarea_set_cursor_pos(prv_log_ta, LV_TEXTAREA_CURSOR_LAST);

	/* Lift the row above the number pad (bottom half of the screen). */
	lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM + PRV_SCR_SIZE / 2, 0);
	lv_obj_update_layout(prv_list);
	lv_area_t a;
	lv_obj_get_coords(prv_log_row, &a);
	int32_t row_centre = (a.y1 + a.y2) / 2;
	lv_obj_scroll_by_bounded(prv_list, 0, PRV_KB_ROW_TARGET_Y - row_centre, LV_ANIM_ON);
}

static void prv_close_number_pad(void)
{
	if (!prv_number_pad_open)
	{
		return;
	}
	prv_number_pad_open = false;

	/* Commit the value: empty -> keep old, otherwise clamp. */
	const char* txt = lv_textarea_get_text(prv_log_ta);
	uint32_t ms = prv_log_period_ms;
	if (txt != NULL && txt[0] != '\0')
	{
		ms = (uint32_t)strtoul(txt, NULL, 10);
		ms = LV_CLAMP(SETTINGS_LOG_PERIOD_MIN_MS, ms, SETTINGS_LOG_PERIOD_MAX_MS);
	}
	prv_set_log_text(ms);
	if (ms != prv_log_period_ms)
	{
		prv_log_period_ms = ms;
		if (prv_cbs != NULL && prv_cbs->log_period_changed != NULL)
		{
			prv_cbs->log_period_changed(ms);
		}
	}

	lv_obj_set_focused(prv_log_ta, false);
	/* Deleting the keyboard from inside its own event chain is unsafe -> defer. */
	lv_async_call(prv_number_pad_close_async, NULL);

	lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM, 0);
	lv_obj_scroll_by_bounded(prv_list, 0, 0, LV_ANIM_ON);
}

static void prv_number_pad_close_async(void* unused)
{
	LV_UNUSED(unused);
	if (!prv_number_pad_open)    /* Could have been re-opened before this ran. */
	{
		ui_helpers_delete_number_pad();
	}
}

/**********		EVENT CALLBACKS		**********/
static void prv_scr_delete_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_number_pad_open)
	{
		prv_number_pad_open = false;
		ui_helpers_delete_number_pad();
	}
	prv_scr = NULL;
	prv_list = NULL;
	prv_brightness_slider = NULL;
	prv_brightness_value_lbl = NULL;
	prv_log_ta = NULL;
	prv_log_row = NULL;
	for (uint32_t i = 0; i < SETTINGS_UNIT_COUNT; i++)
	{
		prv_unit_dd[i] = NULL;
	}
}

static void prv_brightness_cb(lv_event_t* e)
{
	lv_obj_t* slider = lv_event_get_target(e);
	int32_t v = lv_slider_get_value(slider);
	lv_label_set_text_fmt(prv_brightness_value_lbl, "%" LV_PRId32 "%%", v);
	if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED &&
		prv_cbs != NULL && prv_cbs->brightness_changed != NULL)
	{
		prv_cbs->brightness_changed((uint8_t)v);
	}
}

static void prv_unit_cb(lv_event_t* e)
{
	lv_obj_t* dd = lv_event_get_target(e);
	settings_unit_kind_t kind = (settings_unit_kind_t)(uintptr_t)lv_event_get_user_data(e);
	if (prv_cbs != NULL && prv_cbs->unit_changed != NULL)
	{
		prv_cbs->unit_changed(kind, lv_dropdown_get_selected(dd));
	}
}

static void prv_log_ta_cb(lv_event_t* e)
{
	lv_event_code_t code = lv_event_get_code(e);
	switch (code)
	{
		case LV_EVENT_CLICKED:
		case LV_EVENT_FOCUSED:
			if (!prv_number_pad_open)
			{
				prv_open_number_pad();
			}
			break;
		case LV_EVENT_READY:        /* OK key on the number pad */
		case LV_EVENT_CANCEL:
		case LV_EVENT_DEFOCUSED:    /* tapped somewhere else */
			prv_close_number_pad();
			break;
		default:
			break;
	}
}

static void prv_data_transfer_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_cbs != NULL && prv_cbs->data_transfer != NULL)
	{
		prv_cbs->data_transfer();
	}
}

static void prv_calibrate_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_confirm("Run the auto on/off threshold calibration?\n\nStart with the engine off.",
				"Start", prv_calibrate_confirm_cb);
}

static void prv_firmware_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_confirm("Restart into firmware update mode?", "Update", prv_firmware_confirm_cb);
}

static void prv_restore_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_confirm("Restore all settings to factory defaults?", "Restore", prv_restore_confirm_cb);
}

static void prv_calibrate_confirm_cb(lv_event_t* e)
{
	prv_close_msgbox_from_btn(e);
	if (prv_cbs != NULL && prv_cbs->calibrate_auto_on_off != NULL)
	{
		prv_cbs->calibrate_auto_on_off();
	}
}

static void prv_firmware_confirm_cb(lv_event_t* e)
{
	prv_close_msgbox_from_btn(e);
	if (prv_cbs != NULL && prv_cbs->update_firmware != NULL)
	{
		prv_cbs->update_firmware();
	}
}

static void prv_restore_confirm_cb(lv_event_t* e)
{
	prv_close_msgbox_from_btn(e);
	if (prv_cbs != NULL && prv_cbs->restore_defaults != NULL)
	{
		prv_cbs->restore_defaults();
	}
}

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
lv_obj_t* ui_settings_screen_create(lv_obj_t* parent, const ui_settings_screen_cb_t* cbs)
{
	prv_init_styles();
	prv_cbs = cbs;
	prv_scr = parent;
	/* Screen */
	/*prv_scr = lv_obj_create(parent);
	lv_obj_set_style_bg_color(prv_scr, UI_COLOR_BLACK, 0);
	lv_obj_set_style_bg_opa(prv_scr, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(prv_scr, false);
	lv_obj_add_event_cb(prv_scr, prv_scr_delete_cb, LV_EVENT_DELETE, NULL);
*/
	/* Scrolling column */
	prv_list = lv_obj_create(parent);
	lv_obj_remove_style_all(prv_list);
	lv_obj_set_size(prv_list, PRV_SCR_SIZE, PRV_SCR_SIZE);
	lv_obj_set_flex_flow(prv_list, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_top(prv_list, PRV_PAD_TOP, 0);
	lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM, 0);
	lv_obj_set_style_pad_row(prv_list, 0, 0);
	lv_obj_set_scroll_dir(prv_list, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(prv_list, LV_SCROLLBAR_MODE_OFF);
	lv_obj_set_style_text_color(prv_list, UI_COLOR_WHITE, 0);
	//lv_obj_add_event_cb(prv_list, prv_list_scroll_cb, LV_EVENT_SCROLL, NULL);

	prv_create_header(prv_list);
	prv_create_brightness(prv_list);
	prv_create_units(prv_list);
	prv_create_logging(prv_list);
	prv_create_tools(prv_list);


	const ui_settings_screen_values_t defaults =
	{
		.brightness_pct = 80,
		.log_period_ms = 100,
		.pressure_unit = SETTINGS_PRESSURE_KPA,
		.temp_unit = SETTINGS_TEMP_C,
		.speed_unit = SETTINGS_SPEED_KPH,
		.torque_unit = SETTINGS_TORQUE_NM,
	};
	settings_screen_set_values(&defaults);

	lv_obj_update_layout(prv_scr);
	return prv_scr;
}

void settings_screen_set_values(const ui_settings_screen_values_t* values)
{
	if (prv_scr == NULL || values == NULL)
	{
		return;
	}
	uint8_t b = LV_CLAMP(SETTINGS_BRIGHTNESS_MIN, values->brightness_pct, SETTINGS_BRIGHTNESS_MAX);
	lv_slider_set_value(prv_brightness_slider, b, LV_ANIM_OFF);
	lv_label_set_text_fmt(prv_brightness_value_lbl, "%d%%", (int)b);

	lv_dropdown_set_selected(prv_unit_dd[SETTINGS_UNIT_PRESSURE], values->pressure_unit);
	lv_dropdown_set_selected(prv_unit_dd[SETTINGS_UNIT_TEMPERATURE], values->temp_unit);
	lv_dropdown_set_selected(prv_unit_dd[SETTINGS_UNIT_SPEED], values->speed_unit);
	lv_dropdown_set_selected(prv_unit_dd[SETTINGS_UNIT_TORQUE], values->torque_unit);

	prv_log_period_ms = LV_CLAMP(SETTINGS_LOG_PERIOD_MIN_MS, values->log_period_ms, SETTINGS_LOG_PERIOD_MAX_MS);
	prv_set_log_text(prv_log_period_ms);
}
