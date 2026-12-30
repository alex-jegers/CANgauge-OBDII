/**
 * @file ui_gauge_style_editor.c
 * @brief CANgauge gauge style editor (LVGL v9, 480x480 round LCD, 228 ppi).
 *
 * Layout: same as the settings screen, one vertically scrolling column
 * centered on the round display. Sections: Preview, Fonts, Colors, Indicator.
 * Tapping a color opens a full screen color picker (saturation/value area,
 * hue slider and decimal R, G, B entry) on top of the list.
 */

/**********     INCLUDES        **********/
#include "ui_gauge_style_editor.h"
#include "ui_helpers/ui_helpers.h"
#include "ui_helpers/fonts/cg_fonts.h"		//Declares the fonts used by the UI_STYLES_FONT_* defines of ui_styles.h.
#include "ui_styles.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**********		DEFINES		**********/
#define PRV_SCR_SIZE            480
#define PRV_ROW_W               352     /* Fits inside the circle for |y - centre| < ~165 px. */
#define PRV_CTRL_W              148     /* Dropdown / text box width. */
#define PRV_FONT_NAME_DD_W      187     /* Font name dropdown. */
#define PRV_FONT_SIZE_DD_W      68      /* Font size dropdown, sits right of the name dropdown. */
#define PRV_FONT_DD_GAP         10
#define PRV_FONT_DD_PAD         10      /* Side padding of the font dropdowns, the default leaves no room for the text. */
#define PRV_ROW_H               60
#define PRV_PAD_TOP             44
#define PRV_PAD_BOTTOM          150     /* Lets the last row scroll up to the centre. */
#define PRV_KB_ROW_TARGET_Y     150     /* Where the numeric row sits while the number pad is open. */
#define PRV_DD_LIST_MAX_H       220     /* The font dropdown has a lot of entries, keep the list on the screen. */

#define PRV_TEXT_DIM_OPA        LV_OPA_60

#define PRV_NUM_MAX_DIGITS      3       /* Longest numeric value is 3 digits (230, 255, ...). */
#define PRV_RGB_MAX             255

/* Color picker. */
#define PRV_PICKER_PAD_TOP      40
#define PRV_PICKER_W            316     /* Width of the swatch + SV area row and of the hue slider. */
#define PRV_SWATCH_W            64      /* The preview of the color left of the SV area. */
#define PRV_SV_GAP              8
#define PRV_SV_W                (PRV_PICKER_W - PRV_SWATCH_W - PRV_SV_GAP)
#define PRV_SV_H                136
#define PRV_SV_KNOB_SIZE        24
#define PRV_HUE_H               26
#define PRV_HUE_KNOB_SIZE       30      /* The touch areas are this much bigger than what is drawn so the knobs are not clipped at the ends. */
#define PRV_HUE_SEGMENTS        6       /* Gradients are limited to 2 stops so the rainbow is made of 6 gradients. */
#define PRV_HUE_MAX             359
#define PRV_RGB_TA_W            80
#define PRV_PICKER_BTN_W        140
#define PRV_PICKER_MODE_DELAY_MS    250     /* How long the picker keeps the number pad layout after the pad closed. */

/* Choose the black or the white text over a color by how bright it is. */
#define PRV_LIGHT_COLOR_THRESHOLD   140

/**********     TYPEDEFS         **********/
typedef struct
{
	const char* name;           //Name of the data on the gauge.
	const char* units;
	int32_t min;
	int32_t max;
	float value;                //What the preview shows.
} prv_preview_gauge_t;

typedef enum
{
	PRV_FONT_DATA = 0,
	PRV_FONT_DESC,
	PRV_FONT_TICK,
	PRV_FONT_ITEM_COUNT,
} prv_font_item_t;

typedef enum
{
	PRV_COLOR_BG = 0,
	PRV_COLOR_INDICATOR,
	PRV_COLOR_DIVIDER,
	PRV_COLOR_DATA,
	PRV_COLOR_DESC,
	PRV_COLOR_TICK,
	PRV_COLOR_ITEM_COUNT,
} prv_color_item_t;

typedef enum
{
	PRV_INDIC_NEEDLE_START = 0,
	PRV_INDIC_NEEDLE_END,
	PRV_INDIC_WIDTH,
	PRV_INDIC_ROW_COUNT,
} prv_indic_section_row_t;

/**********		STATIC VARIABLES		**********/
static ui_gauges_style_t* prv_style = NULL;						//The style being edited.
static const ui_gauge_style_editor_cb_t* prv_cbs = NULL;		//Structure that holds the function call-backs of the UI elements.

static lv_obj_t* prv_scr = NULL;
static lv_obj_t* prv_list = NULL;
static lv_obj_t* prv_font_name_dd[PRV_FONT_ITEM_COUNT] = { NULL };
static lv_obj_t* prv_font_size_dd[PRV_FONT_ITEM_COUNT] = { NULL };
static lv_obj_t* prv_color_btn[PRV_COLOR_ITEM_COUNT] = { NULL };
static lv_obj_t* prv_indicator_dd = NULL;
static lv_obj_t* prv_indic_section_row[PRV_INDIC_ROW_COUNT] = { NULL };
static const uint8_t prv_indic_section_max[PRV_INDIC_ROW_COUNT] = { 240, 240, 50 }; 
static const uint8_t prv_indic_section_min[PRV_INDIC_ROW_COUNT] = { 0, 0, 0 }; 
static lv_obj_t* prv_indic_sliders[PRV_INDIC_ROW_COUNT] = { NULL };

/* Number pad. */
static lv_obj_t* prv_pad_kb = NULL;			//The number pad from ui_helpers, NULL when it doesn't exist.
static lv_obj_t* prv_pad_ta = NULL;			//The text area the number pad is typing into.
static bool      prv_pad_open = false;
static bool      prv_ignore_focus = false;		//Set while objects are removed from the group, lvgl moves the focus to another text area and that must not open the pad.

/* Color picker. */
static bool      prv_picker_active = false;
static lv_obj_t* prv_picker = NULL;
static lv_obj_t* prv_picker_pill = NULL;		//Small preview of the color, only visible while the number pad is up.
static lv_obj_t* prv_picker_sv_row = NULL;		//Swatch + SV area.
static lv_obj_t* prv_picker_swatch = NULL;
static lv_obj_t* prv_picker_sv = NULL;			//Touch area of the saturation/value area, a knob size bigger than what is drawn.
static lv_obj_t* prv_picker_sv_base = NULL;		//The saturation/value area, white to the hue on x and transparent to black on y.
static lv_obj_t* prv_picker_sv_knob = NULL;
static lv_obj_t* prv_picker_hue = NULL;
static lv_obj_t* prv_picker_hue_knob = NULL;
static lv_obj_t* prv_picker_rgb_ta[3] = { NULL };
static prv_color_item_t prv_picker_item = PRV_COLOR_BG;	//Which color of the style is being edited.
static uint16_t  prv_pick_h = 0;				//0 - 359
static uint8_t   prv_pick_s = 100;				//0 - 100
static uint8_t   prv_pick_v = 100;				//0 - 100
static uint32_t  prv_pick_rgb = 0;				//0xRRGGBB, kept as its own value so typed colors are not changed by HSV rounding.

static lv_style_t prv_style_row;
static lv_style_t prv_style_ctrl;
static lv_style_t prv_style_ctrl_pressed;
static lv_style_t prv_style_ctrl_focused;
static lv_style_t prv_style_dd_list;
static lv_style_t prv_style_dd_list_sel;
static bool       prv_styles_ready = false;
/* Font previews are shared by all three dropdowns. */
static lv_font_t * prv_font_previews[9] = { NULL };

static const char* const prv_font_name_dd_items = "Default\nMuseo Bold\nMuseo Moderno\nOrbitron\nSpace Grotesk\nPress Start\nDigital Italic\n"
													"Roboto\nSansation";

static const char* const prv_font_size_dd_items = 
"9\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22\n23\n24\n25\n26\n27\n28\n"
"29\n30\n31\n32\n33\n34\n35\n36\n37\n38\n39\n40\n41\n42\n43\n44\n45\n46\n47\n48\n"
"49\n50\n51\n52\n53\n54\n55\n56\n57\n58\n59\n60\n61\n62\n63\n64\n65\n66\n67\n68\n"
"69\n70\n71\n72\n73\n74\n75\n76\n77\n78\n79\n80\n81\n82\n83\n84\n85\n86\n87\n88\n"
"89\n90\n91\n92\n93\n94\n95\n96\n97\n98\n99\n100\n101\n102\n103\n104\n105\n106\n107\n108\n"
"109\n110\n111\n112\n113\n114\n115\n116\n117\n118\n119\n120\n121\n122\n123\n124\n125\n126\n127\n128";

static const char* const prv_font_titles[PRV_FONT_ITEM_COUNT] = {
	"Data", "Desc.", "Ticks"
};
static const char* const prv_color_titles[PRV_COLOR_ITEM_COUNT] = {
	"Background", "Indicator", "Divider", "Data text", "Desc. text", "Tick marks"
};
static const char* const prv_indic_section_row_titles[PRV_INDIC_ROW_COUNT] = {
	"Needle Start", "Needle End", "Width"
};

/* What the gauges show in the preview, the index is the gauge index. */
static const prv_preview_gauge_t prv_preview_gauges[4] = {
	{ "Example Desc Label 1",     "rpm",  0,   8000, 3250.0f },
	{ "Example Desc Label 2",   "psi",  0,   30,   14.5f },
	{ "Example Desc Label 3", "F",    100, 260,  195.0f },
	{ "Example Desc Label 4",   "mph",  0,   160,  72.0f },
};

/**********		STATIC FUNCTION DECLRATIONS		**********/
static void prv_init_styles(void);
static lv_obj_t* prv_create_section_header(lv_obj_t* parent, const char* text);
static lv_obj_t* prv_create_row(lv_obj_t* parent, const char* text);
static void prv_create_header(lv_obj_t* parent);
static lv_obj_t* prv_create_action_btn(lv_obj_t* parent, const char* text, bool accent);
static void prv_create_back(lv_obj_t* parent);
static void prv_create_preview(lv_obj_t* parent);
static void prv_create_fonts(lv_obj_t* parent);
static void prv_create_colors(lv_obj_t* parent);
static void prv_create_indicator(lv_obj_t* parent);
static lv_obj_t* prv_create_dropdown(lv_obj_t* row);
static lv_obj_t* prv_create_number_ta(lv_obj_t* parent);
static lv_obj_t* prv_create_slider(lv_obj_t* parent);

static uint32_t* prv_color_field(prv_color_item_t item);
static void prv_num_limits(prv_indic_section_row_t item, int32_t* min, int32_t* max);
static void prv_sanitize_style(void);
static void prv_update_color_btn(prv_color_item_t item);
static void prv_update_indicator_rows(void);
static void prv_set_indic_slider(prv_indic_section_row_t row, uint32_t val);
static void prv_refresh_widgets(void);
static void prv_notify_style_changed(void);
static void prv_set_ta_value(lv_obj_t* ta, uint32_t val);

static void prv_open_pad(lv_obj_t* ta);
static void prv_close_pad(void);
static void prv_commit_ta(lv_obj_t* ta);
static void prv_style_number_pad(lv_obj_t* kb);
static bool prv_is_rgb_ta(lv_obj_t* ta);

static void prv_picker_create(prv_color_item_t item);
static void prv_picker_close(void);
static void prv_picker_set_pad_mode(bool en);
static void prv_picker_apply_hsv(void);						//Call after h, s or v changed.
static void prv_picker_apply_rgb(uint32_t rgb);				//Call after the color was typed in.
static void prv_picker_refresh(bool update_tas);
static void prv_picker_commit_rgb(void);					//Reads the 3 text areas.
static void prv_picker_touch_in_obj(lv_obj_t* obj, int32_t* x, int32_t* y);

static void prv_scr_delete_cb(lv_event_t* e);
static void prv_font_dd_cb(lv_event_t* e);
static void prv_font_list_draw_cb(lv_event_t* e);
static void prv_picker_reset(void);
static void prv_picker_delete_cb(lv_event_t* e);
static void prv_picker_delete_async(void* picker);
static void prv_pad_close_async(void* unused);
static void prv_picker_mode_timer_cb(lv_timer_t* timer);
static void prv_ta_cb(lv_event_t* e);
static void prv_color_btn_cb(lv_event_t* e);
static void prv_indicator_cb(lv_event_t* e);
static void prv_indic_slider_event_cb(lv_event_t* e);
static void prv_preview_btn_cb(lv_event_t* e);
static void prv_preview_closed_cb(lv_event_t* e);
static void prv_back_cb(lv_event_t* e);
static void prv_sv_cb(lv_event_t* e);
static void prv_hue_cb(lv_event_t* e);
static void prv_picker_done_cb(lv_event_t* e);
static void prv_picker_cancel_cb(lv_event_t* e);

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
	lv_style_set_border_color(&prv_style_row, lv_color_hex(UI_COLOR_DARK_GRAY));
	lv_style_set_radius(&prv_style_row, 0);
	lv_style_set_pad_all(&prv_style_row, 0);
	lv_style_set_pad_left(&prv_style_row, 6);
	lv_style_set_width(&prv_style_row, PRV_ROW_W);
	lv_style_set_height(&prv_style_row, PRV_ROW_H);

	/* Pill shaped input controls (dropdowns, text box). */
	lv_style_init(&prv_style_ctrl);
	lv_style_set_bg_color(&prv_style_ctrl, lv_color_hex(UI_COLOR_DARK_GRAY));
	lv_style_set_bg_opa(&prv_style_ctrl, LV_OPA_COVER);
	lv_style_set_border_width(&prv_style_ctrl, 2);
	lv_style_set_border_color(&prv_style_ctrl, lv_color_hex(UI_COLOR_DARK_GRAY));
	lv_style_set_radius(&prv_style_ctrl, LV_RADIUS_CIRCLE);
	lv_style_set_text_color(&prv_style_ctrl, lv_color_hex(UI_COLOR_WHITE));
	lv_style_set_text_font(&prv_style_ctrl, UI_STYLES_FONT_CTRL);
	lv_style_set_pad_left(&prv_style_ctrl, 18);
	lv_style_set_pad_right(&prv_style_ctrl, 16);
	lv_style_set_pad_top(&prv_style_ctrl, 10);
	lv_style_set_pad_bottom(&prv_style_ctrl, 10);
	lv_style_set_shadow_width(&prv_style_ctrl, 0);
	lv_style_set_outline_width(&prv_style_ctrl, 0);
	lv_style_set_width(&prv_style_ctrl, PRV_CTRL_W);

	lv_style_init(&prv_style_ctrl_pressed);
	lv_style_set_bg_color(&prv_style_ctrl_pressed, lv_color_hex(UI_COLOR_GRAY));
	lv_style_set_border_color(&prv_style_ctrl_pressed, lv_color_hex(UI_COLOR_GRAY));

	lv_style_init(&prv_style_ctrl_focused);
	lv_style_set_border_color(&prv_style_ctrl_focused, lv_color_hex(UI_COLOR_RED));

	/* Dropdown pop-up list. */
	lv_style_init(&prv_style_dd_list);
	lv_style_set_bg_color(&prv_style_dd_list, lv_color_hex(UI_COLOR_DARK_GRAY));
	lv_style_set_bg_opa(&prv_style_dd_list, LV_OPA_COVER);
	lv_style_set_border_width(&prv_style_dd_list, 2);
	lv_style_set_border_color(&prv_style_dd_list, lv_color_hex(UI_COLOR_GRAY));
	lv_style_set_radius(&prv_style_dd_list, 20);
	lv_style_set_text_color(&prv_style_dd_list, lv_color_hex(UI_COLOR_WHITE));
	lv_style_set_text_font(&prv_style_dd_list, UI_STYLES_FONT_CTRL);
	lv_style_set_text_line_space(&prv_style_dd_list, 22);    /* Tall, finger friendly options. */
	lv_style_set_pad_all(&prv_style_dd_list, 14);
	lv_style_set_pad_left(&prv_style_dd_list, 18);
	lv_style_set_shadow_width(&prv_style_dd_list, 0);
	lv_style_set_clip_corner(&prv_style_dd_list, true);
	lv_style_set_max_height(&prv_style_dd_list, PRV_DD_LIST_MAX_H);

	lv_style_init(&prv_style_dd_list_sel);
	lv_style_set_bg_color(&prv_style_dd_list_sel, lv_color_hex(UI_COLOR_RED));
	lv_style_set_bg_opa(&prv_style_dd_list_sel, LV_OPA_COVER);
	lv_style_set_text_color(&prv_style_dd_list_sel, lv_color_hex(UI_COLOR_WHITE));
}

static lv_obj_t* prv_create_section_header(lv_obj_t* parent, const char* text)
{
	lv_obj_t* lbl = lv_label_create(parent);
	lv_label_set_text(lbl, text);
	lv_obj_set_width(lbl, PRV_ROW_W);
	lv_obj_set_style_text_font(lbl, UI_STYLES_FONT_SECTION, 0);
	lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COLOR_RED), 0);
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
	lv_obj_set_style_text_font(lbl, UI_STYLES_FONT_LABEL, 0);
	lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
	return row;
}

static void prv_create_header(lv_obj_t* parent)
{
	lv_obj_t* title = lv_label_create(parent);
	lv_label_set_text(title, "Gauge Style");
	lv_obj_set_style_text_font(title, UI_STYLES_FONT_TITLE, 0);
	lv_obj_set_style_text_color(title, lv_color_hex(UI_COLOR_WHITE), 0);

	/* Small red accent bar under the title. */
	lv_obj_t* bar = lv_obj_create(parent);
	lv_obj_remove_style_all(bar);
	lv_obj_set_size(bar, 32, 4);
	lv_obj_set_style_radius(bar, 2, 0);
	lv_obj_set_style_bg_color(bar, lv_color_hex(UI_COLOR_RED), 0);
	lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
	lv_obj_set_style_margin_top(bar, 6, 0);
}

static lv_obj_t* prv_create_action_btn(lv_obj_t* parent, const char* text, bool accent)
{
	lv_obj_t* btn = ui_helpers_create_btn_with_text(parent, text, UI_STYLES_FONT_LABEL);
	lv_obj_set_width(btn, PRV_ROW_W);
	lv_obj_set_style_margin_top(btn, 12, 0);
	lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_DARK_GRAY), LV_STATE_PRESSED);
	lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);

	if (accent)
	{
		lv_obj_t* lbl = lv_obj_get_child(btn, 0);
		lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_RED), 0);
		lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COLOR_RED), 0);
		lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_DARK_RED), LV_STATE_PRESSED);
	}
	return btn;
}

static void prv_create_back(lv_obj_t* parent)
{
	lv_obj_t* btn = prv_create_action_btn(parent, LV_SYMBOL_LEFT "   Back", false);
	lv_obj_add_event_cb(btn, prv_back_cb, LV_EVENT_CLICKED, NULL);
}

static void prv_create_preview(lv_obj_t* parent)
{
	prv_create_section_header(parent, "PREVIEW");

	lv_obj_t* row = prv_create_row(parent, "Gauges");
	const int32_t btn_w = 52;
	const int32_t btn_gap = 8;
	for (uint32_t i = 0; i < 4; i++)
	{
		char txt[2] = { (char)('1' + i), '\0' };
		lv_obj_t* btn = ui_helpers_create_btn_with_text(row, txt, UI_STYLES_FONT_LABEL);
		lv_obj_set_size(btn, btn_w, 48);
		lv_obj_set_style_pad_all(btn, 0, 0);
		lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_DARK_GRAY), 0);
		lv_obj_set_style_bg_color(btn, lv_color_hex(UI_COLOR_RED), LV_STATE_PRESSED);
		lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);
		lv_obj_align(btn, LV_ALIGN_RIGHT_MID, -(int32_t)(3 - i) * (btn_w + btn_gap), 0);
		lv_obj_add_event_cb(btn, prv_preview_btn_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)(i + 1));
	}
}

/** Applies the shared dropdown look to a dropdown that is a child of row. */
static lv_obj_t* prv_create_dropdown(lv_obj_t* row)
{
	lv_obj_t* dd = lv_dropdown_create(row);
	lv_dropdown_set_symbol(dd, LV_SYMBOL_DOWN);
	lv_obj_add_style(dd, &prv_style_ctrl, 0);
	lv_obj_add_style(dd, &prv_style_ctrl_pressed, LV_STATE_PRESSED);
	lv_obj_add_style(dd, &prv_style_ctrl_focused, LV_STATE_CHECKED);   /* CHECKED == list open */
	lv_obj_set_style_text_font(dd, UI_STYLES_FONT_SMALL, LV_PART_INDICATOR);
	lv_obj_set_style_text_opa(dd, PRV_TEXT_DIM_OPA, LV_PART_INDICATOR);
	lv_obj_align(dd, LV_ALIGN_RIGHT_MID, 0, 0);

	lv_obj_t* list = lv_dropdown_get_list(dd);
	lv_obj_add_style(list, &prv_style_dd_list, 0);
	lv_obj_add_style(list, &prv_style_dd_list_sel, LV_PART_SELECTED | LV_STATE_CHECKED);
	lv_obj_add_style(list, &prv_style_dd_list_sel, LV_PART_SELECTED | LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(list, lv_color_hex(UI_COLOR_GRAY), LV_PART_SELECTED | LV_STATE_PRESSED);
	return dd;
}

static lv_obj_t* prv_create_number_ta(lv_obj_t* parent)
{
	lv_obj_t* ta = lv_textarea_create(parent);
	lv_textarea_set_one_line(ta, true);
	lv_textarea_set_accepted_chars(ta, "0123456789");
	lv_textarea_set_max_length(ta, PRV_NUM_MAX_DIGITS);
	lv_obj_add_style(ta, &prv_style_ctrl, 0);
	lv_obj_add_style(ta, &prv_style_ctrl_focused, LV_STATE_FOCUSED);
	lv_obj_set_scroll_on_focus(ta, false);
	lv_obj_set_scrollbar_mode(ta, LV_SCROLLBAR_MODE_OFF);
	/* Red cursor */
	lv_obj_set_style_border_color(ta, lv_color_hex(UI_COLOR_RED), LV_PART_CURSOR | LV_STATE_FOCUSED);
	lv_obj_set_style_border_width(ta, 2, LV_PART_CURSOR | LV_STATE_FOCUSED);
	lv_obj_add_event_cb(ta, prv_ta_cb, LV_EVENT_ALL, NULL);
	return ta;
}

static lv_obj_t* prv_create_slider(lv_obj_t* parent)
{

}

static void prv_create_fonts(lv_obj_t* parent)
{
	prv_create_section_header(parent, "FONTS");

	for (uint32_t i = 0; i < PRV_FONT_ITEM_COUNT; i++)
	{
		lv_obj_t* row = prv_create_row(parent, prv_font_titles[i]);

		lv_obj_t* size_dd = prv_create_dropdown(row);
		prv_font_size_dd[i] = size_dd;
		lv_obj_set_width(size_dd, PRV_FONT_SIZE_DD_W);
		lv_obj_set_style_pad_hor(size_dd, PRV_FONT_DD_PAD, 0);
		lv_obj_add_event_cb(prv_font_size_dd[i], prv_font_dd_cb, LV_EVENT_VALUE_CHANGED, NULL);

		lv_obj_t* name_dd = prv_create_dropdown(row);
		prv_font_name_dd[i] = name_dd;
		lv_obj_set_width(name_dd, PRV_FONT_NAME_DD_W);
		lv_obj_set_style_pad_hor(name_dd, PRV_FONT_DD_PAD, 0);
		lv_obj_align(name_dd, LV_ALIGN_RIGHT_MID, -(PRV_FONT_SIZE_DD_W + PRV_FONT_DD_GAP), 0);
		lv_obj_add_event_cb(prv_font_name_dd[i], prv_font_dd_cb, LV_EVENT_VALUE_CHANGED, NULL);
		lv_dropdown_clear_options(size_dd);
		lv_dropdown_clear_options(name_dd);

		lv_dropdown_set_options_static(name_dd, prv_font_name_dd_items);
        lv_obj_t* font_list = lv_dropdown_get_list(name_dd);
        /* Keep the label for LVGL's native option geometry and hit testing. */
        lv_obj_set_style_text_opa(lv_obj_get_child(font_list, 0), LV_OPA_TRANSP, 0);
        lv_obj_add_event_cb(font_list, prv_font_list_draw_cb, LV_EVENT_DRAW_MAIN_END, name_dd);
		lv_dropdown_set_options_static(size_dd, prv_font_size_dd_items);

		////if (cg_fonts_get_number_of_fonts() != 0)
		//{
			//TODO: Implement this later when storing fonts externally is supported.
			// I'll want to add options to the dropdown if there are fonts stored externally.
		//}
		const lv_font_t* const fonts[PRV_FONT_ITEM_COUNT] = { prv_style->data_font, prv_style->desc_font, prv_style->tick_font };
		uint8_t const font_sizes[PRV_FONT_ITEM_COUNT] = { prv_style->data_font_size, prv_style->desc_font_size, prv_style->tick_font_size };
		const char* const font_names[PRV_FONT_ITEM_COUNT] = { prv_style->data_font_name, prv_style->desc_font_name, prv_style->tick_font_name };
		

			/* If the font object is NULL the name and size are invalid, clear out the dd's. */

			if (fonts[i] == NULL)
			{
				lv_dropdown_set_selected(prv_font_name_dd[i], 0);
				lv_dropdown_set_text(prv_font_size_dd[i], " ");
				continue;
			}
			/* Figure out which index the font name is in the dd and set the dd to that index. 
			* If it's not in there, skip it. 
			*/
			int32_t x = lv_dropdown_get_option_index(prv_font_name_dd[i], font_names[i]);
			if (x != -1)	{ lv_dropdown_set_selected(prv_font_name_dd[i], x); }
			else			{ lv_dropdown_set_text(prv_font_name_dd[i], " "); }
			
			if (font_sizes[i] >= 9)	{ lv_dropdown_set_selected(prv_font_size_dd[i], font_sizes[i] - 9); }
			else					{ lv_dropdown_set_text(prv_font_size_dd[i], " "); }
	}
}

static void prv_create_colors(lv_obj_t* parent)
{
	prv_create_section_header(parent, "COLORS");

	for (uint32_t i = 0; i < PRV_COLOR_ITEM_COUNT; i++)
	{
		lv_obj_t* row = prv_create_row(parent, prv_color_titles[i]);

		/* The button is a swatch of the color with its R, G, B values on top. */
		lv_obj_t* btn = lv_button_create(row);
		prv_color_btn[i] = btn;
		lv_obj_add_style(btn, &prv_style_ctrl, 0);
		lv_obj_set_style_pad_all(btn, 0, 0);
		lv_obj_set_height(btn, 44);
		lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_GRAY), 0);
		lv_obj_set_style_border_color(btn, lv_color_hex(UI_COLOR_WHITE), LV_STATE_PRESSED);
		lv_obj_set_style_outline_width(btn, 0, LV_STATE_FOCUS_KEY);
		lv_obj_align(btn, LV_ALIGN_RIGHT_MID, 0, 0);

		lv_obj_t* lbl = lv_label_create(btn);
		lv_obj_set_style_text_font(lbl, UI_STYLES_FONT_SMALL, 0);
		lv_obj_center(lbl);

		lv_obj_add_event_cb(btn, prv_color_btn_cb, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
	}
}

static void prv_create_indicator(lv_obj_t* parent)
{
	prv_create_section_header(parent, "INDICATOR");

	lv_obj_t* row = prv_create_row(parent, "Type");
	prv_indicator_dd = prv_create_dropdown(row);
	lv_dropdown_set_options_static(prv_indicator_dd, "Needle\nArc");		/* Same order as ui_gauges_indicator_t. */
	lv_obj_add_event_cb(prv_indicator_dd, prv_indicator_cb, LV_EVENT_VALUE_CHANGED, NULL);

	for (uint32_t i = 0; i < PRV_INDIC_ROW_COUNT; i++)
	{
		row = prv_create_row(parent, prv_indic_section_row_titles[i]);
		prv_indic_section_row[i] = row;		//This does need a public static member for when we hide it when the DD is changed.
		lv_obj_set_height(row, 96);
		lv_obj_align(lv_obj_get_child(row, 0), LV_ALIGN_TOP_LEFT, 0, 10);


		/* Create the slider. */
		lv_obj_t* slider = lv_slider_create(row);
		prv_indic_sliders[i] = slider;
		lv_slider_set_range(slider, prv_indic_section_min[i], prv_indic_section_max[i]);
		lv_obj_set_size(slider, PRV_ROW_W - 40, 10);
		lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, -3, -22);
		ui_styles_slider(slider);

		/* Create a label to show the slider value. */
		lv_obj_t* slider_lbl = lv_label_create(row);
		lv_obj_set_style_text_font(slider_lbl, UI_STYLES_FONT_LABEL, 0);
		lv_obj_set_style_text_color(slider_lbl, lv_color_hex(UI_COLOR_WHITE), 0);
		lv_obj_set_style_text_opa(slider_lbl, PRV_TEXT_DIM_OPA, 0);
		lv_obj_align(slider_lbl, LV_ALIGN_TOP_RIGHT, -8, 10);
		
		/* Make the user data of the slider the label so it can be updated. */
		lv_obj_set_user_data(slider, slider_lbl);

		/* 
		* Create an event callback for when the slider is changed and
		* make the user data in the event the label so we can set the 
		* text of the label when the event is called.
		*/
		lv_obj_add_event_cb(slider, prv_indic_slider_event_cb, LV_EVENT_VALUE_CHANGED, slider_lbl);
		lv_obj_add_event_cb(slider, prv_indic_slider_event_cb, LV_EVENT_RELEASED, slider_lbl);
	}
}


static uint32_t* prv_color_field(prv_color_item_t item)
{
	switch (item)
	{
		case PRV_COLOR_BG:
			return &prv_style->bg_color;
		case PRV_COLOR_INDICATOR:
			return &prv_style->indicator_color;
		case PRV_COLOR_DIVIDER:
			return &prv_style->divider_color;
		case PRV_COLOR_DATA:
			return &prv_style->data_lbl_color;
		case PRV_COLOR_DESC:
			return &prv_style->desc_lbl_color;
		default:
			return &prv_style->tick_color;
	}
}

/** The start can't pass the end and the end can't go below the start, so the limits depend on the other value. */
static void prv_num_limits(prv_indic_section_row_t item, int32_t* min, int32_t* max)
{
	switch (item)
	{
		case PRV_INDIC_NEEDLE_START:
			*min = UI_GAUGE_STYLE_EDITOR_NEEDLE_START_MIN;
			*max = LV_MIN(UI_GAUGE_STYLE_EDITOR_NEEDLE_START_MAX,
						(int32_t)prv_style->needle_end - UI_GAUGE_STYLE_EDITOR_NEEDLE_MIN_LENGTH);
			break;
		case PRV_INDIC_NEEDLE_END:
			*min = LV_MAX(UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MIN,
						(int32_t)prv_style->needle_start + UI_GAUGE_STYLE_EDITOR_NEEDLE_MIN_LENGTH);
			*max = UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MAX;
			break;
		default:
			*min = UI_GAUGE_STYLE_EDITOR_INDICATOR_WIDTH_MIN;
			*max = UI_GAUGE_STYLE_EDITOR_INDICATOR_WIDTH_MAX;
			break;
	}
}








/** Brings values that came from outside (i.e. a file) inside of the limits. */
static void prv_sanitize_style(void)
{
	prv_style->needle_end = LV_CLAMP(UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MIN, prv_style->needle_end, UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MAX);
	int32_t min;
	int32_t max;
	prv_num_limits(PRV_INDIC_NEEDLE_START, &min, &max);
	prv_style->needle_start = LV_CLAMP(min, prv_style->needle_start, max);
	prv_num_limits(PRV_INDIC_NEEDLE_END, &min, &max);
	prv_style->needle_end = LV_CLAMP(min, prv_style->needle_end, max);
	prv_num_limits(PRV_INDIC_WIDTH, &min, &max);
	prv_style->indicator_width = LV_CLAMP(min, prv_style->indicator_width, max);
	prv_style->bg_color &= 0xFFFFFF;
	prv_style->indicator_color &= 0xFFFFFF;
	prv_style->divider_color &= 0xFFFFFF;
	prv_style->data_lbl_color &= 0xFFFFFF;
	prv_style->desc_lbl_color &= 0xFFFFFF;
	prv_style->tick_color &= 0xFFFFFF;
	if (prv_style->indicator != UI_GAUGES_INDICATOR_ARC)
	{
		prv_style->indicator = UI_GAUGES_INDICATOR_NEEDLE;
	}
}

static void prv_update_color_btn(prv_color_item_t item)
{
	uint32_t rgb = *prv_color_field(item);
	uint32_t r = (rgb >> 16) & 0xFF;
	uint32_t g = (rgb >> 8) & 0xFF;
	uint32_t b = rgb & 0xFF;

	lv_obj_t* btn = prv_color_btn[item];
	lv_obj_set_style_bg_color(btn, lv_color_hex(rgb), 0);
	lv_obj_set_style_bg_color(btn, lv_color_hex(rgb), LV_STATE_PRESSED);

	lv_obj_t* lbl = lv_obj_get_child(btn, 0);
	lv_label_set_text_fmt(lbl, "%u, %u, %u", (unsigned)r, (unsigned)g, (unsigned)b);
	uint32_t brightness = (r * 299 + g * 587 + b * 114) / 1000;
	lv_obj_set_style_text_color(lbl, lv_color_hex(brightness > PRV_LIGHT_COLOR_THRESHOLD ? UI_COLOR_BLACK : UI_COLOR_WHITE), 0);
}

/** The needle end has no meaning for the arc, so the row is hidden. */
static void prv_update_indicator_rows(void)
{
	if (prv_style->indicator == UI_GAUGES_INDICATOR_ARC)
	{
		lv_obj_set_hidden(prv_indic_section_row[PRV_INDIC_NEEDLE_END], true);
		lv_obj_set_hidden(prv_indic_section_row[PRV_INDIC_NEEDLE_START], true);
	}
	else
	{
		lv_obj_set_hidden(prv_indic_section_row[PRV_INDIC_NEEDLE_END], false);
		lv_obj_set_hidden(prv_indic_section_row[PRV_INDIC_NEEDLE_START], false);
	}
}

static void prv_set_indic_slider(prv_indic_section_row_t row, uint32_t val)
{
	lv_slider_set_value(prv_indic_sliders[row], val, LV_ANIM_OFF);
	lv_obj_t* lbl = lv_obj_get_user_data(prv_indic_sliders[row]);
	lv_label_set_text_fmt(lbl, "%lu px", val);
	switch (row)
	{
	case PRV_INDIC_NEEDLE_START:
		prv_style->needle_start = val;
		break;
	case PRV_INDIC_NEEDLE_END:
		prv_style->needle_end = val;
		break;
	case PRV_INDIC_WIDTH:
		prv_style->indicator_width = val;
		break;
	case PRV_INDIC_ROW_COUNT:
		break;
	}
}

static void prv_refresh_widgets(void)
{
	for (uint32_t i = 0; i < PRV_COLOR_ITEM_COUNT; i++)
	{
		prv_update_color_btn((prv_color_item_t)i);
	}

	lv_dropdown_set_selected(prv_indicator_dd, (uint32_t)prv_style->indicator);
	prv_set_indic_slider(PRV_INDIC_NEEDLE_START, prv_style->needle_start);
	prv_set_indic_slider(PRV_INDIC_NEEDLE_END, prv_style->needle_end);
	prv_set_indic_slider(PRV_INDIC_WIDTH, prv_style->indicator_width);
	prv_update_indicator_rows();
}

static void prv_notify_style_changed(void)
{
	if (prv_cbs != NULL && prv_cbs->style_changed != NULL)
	{
		prv_cbs->style_changed();
	}
}

static void prv_set_ta_value(lv_obj_t* ta, uint32_t val)
{
	char buf[12];
	lv_snprintf(buf, sizeof(buf), "%" LV_PRIu32, val);
	lv_textarea_set_text(ta, buf);
}

static bool prv_is_rgb_ta(lv_obj_t* ta)
{
	for (uint32_t i = 0; i < 3; i++)
	{
		if (prv_picker_rgb_ta[i] == ta)
		{
			return true;
		}
	}
	return false;
}

static void prv_style_number_pad(lv_obj_t* kb)
{
	/* Match the screen: black pad, dark keys, red OK key. */
	lv_obj_set_style_bg_color(kb, lv_color_hex(UI_COLOR_BLACK), 0);
	lv_obj_set_style_bg_opa(kb, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(kb, 0, 0);
	lv_obj_set_style_radius(kb, 0, 0);
	lv_obj_set_style_pad_top(kb, 12, 0);
	lv_obj_set_style_pad_hor(kb, 40, 0);
	lv_obj_set_style_pad_row(kb, 8, 0);
	lv_obj_set_style_pad_column(kb, 8, 0);
	lv_obj_set_style_bg_color(kb, lv_color_hex(UI_COLOR_DARK_GRAY), LV_PART_ITEMS);
	lv_obj_set_style_bg_color(kb, lv_color_hex(UI_COLOR_GRAY), LV_PART_ITEMS | LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(kb, lv_color_hex(UI_COLOR_RED), LV_PART_ITEMS | LV_STATE_CHECKED);
	lv_obj_set_style_text_color(kb, lv_color_hex(UI_COLOR_WHITE), LV_PART_ITEMS);
	lv_obj_set_style_text_font(kb, UI_STYLES_FONT_LABEL, LV_PART_ITEMS);
	lv_obj_set_style_radius(kb, 14, LV_PART_ITEMS);
	lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
	lv_obj_set_style_shadow_width(kb, 0, LV_PART_ITEMS);
}

/**
 * Opens the number pad (or moves it to another text area if it's already up).
 * In the list the row is scrolled above the pad, in the color picker the SV
 * area and the hue slider are hidden so the R, G, B boxes move above the pad.
 */
static void prv_open_pad(lv_obj_t* ta)
{
	if (!prv_pad_open)
	{
		prv_pad_kb = ui_helpers_load_number_pad();
		prv_pad_open = true;
		prv_style_number_pad(prv_pad_kb);
	}
	prv_pad_ta = ta;
	lv_keyboard_set_textarea(prv_pad_kb, ta);
	lv_textarea_set_cursor_pos(ta, LV_TEXTAREA_CURSOR_LAST);

	if (prv_picker_active)
	{
		prv_picker_set_pad_mode(true);
		return;
	}

	/* Lift the row above the number pad (bottom half of the screen). */
	lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM + PRV_SCR_SIZE / 2, 0);
	lv_obj_update_layout(prv_list);
	lv_area_t a;
	lv_obj_get_coords(lv_obj_get_parent(ta), &a);
	int32_t row_centre = (a.y1 + a.y2) / 2;
	lv_obj_scroll_by_bounded(prv_list, 0, PRV_KB_ROW_TARGET_Y - row_centre, LV_ANIM_ON);
}

static void prv_close_pad(void)
{
	if (!prv_pad_open)
	{
		return;
	}
	prv_pad_open = false;

	lv_obj_t* ta = prv_pad_ta;
	prv_pad_ta = NULL;
	if (ta != NULL)
	{
		lv_obj_set_focused(ta, false);
	}
	/* Deleting the keyboard from inside its own event chain is unsafe -> defer. */
	lv_async_call(prv_pad_close_async, NULL);

	if (prv_picker_active)
	{
		/*
		 * Don't put the picker back right away. If the pad closed because the
		 * Done/Cancel button was pressed, the button would move out from under
		 * the finger and the press would be lost. Also keeps the layout still
		 * when the user goes from one box to the next one.
		 */
		lv_timer_t* timer = lv_timer_create(prv_picker_mode_timer_cb, PRV_PICKER_MODE_DELAY_MS, NULL);
		lv_timer_set_repeat_count(timer, 1);
	}
	else if (prv_list != NULL)
	{
		lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM, 0);
		lv_obj_scroll_by_bounded(prv_list, 0, 0, LV_ANIM_ON);
	}
}

/** Commit the value of a text area: empty -> keep old, otherwise clamp. */
static void prv_commit_ta(lv_obj_t* ta)
{
	if (ta == NULL)
	{
		return;
	}
	prv_picker_commit_rgb();
}

/**********		COLOR PICKER		**********/
static void prv_picker_create(prv_color_item_t item)
{
	prv_picker_item = item;
	prv_picker_active = true;

	/* Covers the whole list. Column: title, pill (number pad only), SV row, hue slider, RGB boxes, buttons. */
	prv_picker = lv_obj_create(prv_scr);
	lv_obj_remove_style_all(prv_picker);
	lv_obj_set_size(prv_picker, PRV_SCR_SIZE, PRV_SCR_SIZE);
	lv_obj_set_style_bg_color(prv_picker, lv_color_hex(UI_COLOR_BLACK), 0);
	lv_obj_set_style_bg_opa(prv_picker, LV_OPA_COVER, 0);
	lv_obj_set_flex_flow(prv_picker, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_picker, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_top(prv_picker, PRV_PICKER_PAD_TOP, 0);
	lv_obj_set_style_pad_row(prv_picker, 8, 0);
	lv_obj_set_scrollable(prv_picker, false);
	lv_obj_add_event_cb(prv_picker, prv_picker_delete_cb, LV_EVENT_DELETE, NULL);

	/* Title: which color is being edited. */
	lv_obj_t* title = lv_label_create(prv_picker);
	lv_label_set_text(title, prv_color_titles[item]);
	lv_obj_set_style_text_font(title, UI_STYLES_FONT_SECTION, 0);
	lv_obj_set_style_text_color(title, lv_color_hex(UI_COLOR_RED), 0);
	lv_obj_set_style_text_letter_space(title, 2, 0);

	/* Small preview of the color for when the swatch is hidden by the number pad. */
	prv_picker_pill = lv_obj_create(prv_picker);
	lv_obj_remove_style_all(prv_picker_pill);
	lv_obj_set_size(prv_picker_pill, 120, 28);
	lv_obj_set_style_radius(prv_picker_pill, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_opa(prv_picker_pill, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(prv_picker_pill, 2, 0);
	lv_obj_set_style_border_color(prv_picker_pill, lv_color_hex(UI_COLOR_GRAY), 0);
	lv_obj_set_clickable(prv_picker_pill, false);
	lv_obj_set_hidden(prv_picker_pill, true);

	/* Swatch + SV area. */
	prv_picker_sv_row = lv_obj_create(prv_picker);
	lv_obj_remove_style_all(prv_picker_sv_row);
	lv_obj_set_size(prv_picker_sv_row, PRV_SWATCH_W + PRV_SV_GAP + PRV_SV_W + PRV_SV_KNOB_SIZE, PRV_SV_H + PRV_SV_KNOB_SIZE);
	lv_obj_set_flex_flow(prv_picker_sv_row, LV_FLEX_FLOW_ROW);
	lv_obj_set_style_pad_column(prv_picker_sv_row, PRV_SV_GAP, 0);
	lv_obj_set_scrollable(prv_picker_sv_row, false);

	prv_picker_swatch = lv_obj_create(prv_picker_sv_row);
	lv_obj_remove_style_all(prv_picker_swatch);
	lv_obj_set_size(prv_picker_swatch, PRV_SWATCH_W, PRV_SV_H);
	lv_obj_set_style_margin_top(prv_picker_swatch, PRV_SV_KNOB_SIZE / 2, 0);
	lv_obj_set_style_radius(prv_picker_swatch, 12, 0);
	lv_obj_set_style_bg_opa(prv_picker_swatch, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(prv_picker_swatch, 2, 0);
	lv_obj_set_style_border_color(prv_picker_swatch, lv_color_hex(UI_COLOR_GRAY), 0);
	lv_obj_set_clickable(prv_picker_swatch, false);

	/* Touch area. Children are clipped to their parent, the margin keeps the knob whole when it is on the edge of the SV area. */
	prv_picker_sv = lv_obj_create(prv_picker_sv_row);
	lv_obj_remove_style_all(prv_picker_sv);
	lv_obj_set_size(prv_picker_sv, PRV_SV_W + PRV_SV_KNOB_SIZE, PRV_SV_H + PRV_SV_KNOB_SIZE);
	lv_obj_set_scrollable(prv_picker_sv, false);
	lv_obj_add_event_cb(prv_picker_sv, prv_sv_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(prv_picker_sv, prv_sv_cb, LV_EVENT_PRESSING, NULL);

	/*
	 * The SV area is 2 gradients on top of each other (no frame buffer):
	 * white -> pure hue from left to right, then transparent -> black from
	 * top to bottom on top of that.
	 */
	prv_picker_sv_base = lv_obj_create(prv_picker_sv);
	lv_obj_remove_style_all(prv_picker_sv_base);
	lv_obj_set_pos(prv_picker_sv_base, PRV_SV_KNOB_SIZE / 2, PRV_SV_KNOB_SIZE / 2);
	lv_obj_set_size(prv_picker_sv_base, PRV_SV_W, PRV_SV_H);
	lv_obj_set_style_radius(prv_picker_sv_base, 12, 0);
	lv_obj_set_style_bg_opa(prv_picker_sv_base, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(prv_picker_sv_base, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_set_style_bg_grad_dir(prv_picker_sv_base, LV_GRAD_DIR_HOR, 0);
	lv_obj_set_scrollable(prv_picker_sv_base, false);
	lv_obj_set_clickable(prv_picker_sv_base, false);

	lv_obj_t* shade = lv_obj_create(prv_picker_sv_base);
	lv_obj_remove_style_all(shade);
	lv_obj_set_size(shade, PRV_SV_W, PRV_SV_H);
	lv_obj_set_style_radius(shade, 12, 0);		/* Rounded like the SV area, not clipped, so the knob can sit on the edge. */
	lv_obj_set_style_bg_opa(shade, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(shade, lv_color_hex(UI_COLOR_TRUE_BLACK), 0);
	lv_obj_set_style_bg_main_opa(shade, LV_OPA_TRANSP, 0);
	lv_obj_set_style_bg_grad_color(shade, lv_color_hex(UI_COLOR_TRUE_BLACK), 0);
	lv_obj_set_style_bg_grad_opa(shade, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_grad_dir(shade, LV_GRAD_DIR_VER, 0);
	lv_obj_set_clickable(shade, false);

	prv_picker_sv_knob = lv_obj_create(prv_picker_sv);
	lv_obj_remove_style_all(prv_picker_sv_knob);
	lv_obj_set_size(prv_picker_sv_knob, PRV_SV_KNOB_SIZE, PRV_SV_KNOB_SIZE);
	lv_obj_set_style_radius(prv_picker_sv_knob, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_border_width(prv_picker_sv_knob, 3, 0);
	lv_obj_set_style_border_color(prv_picker_sv_knob, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_set_style_outline_width(prv_picker_sv_knob, 1, 0);
	lv_obj_set_style_outline_color(prv_picker_sv_knob, lv_color_hex(UI_COLOR_TRUE_BLACK), 0);
	lv_obj_set_clickable(prv_picker_sv_knob, false);
	lv_obj_set_floating(prv_picker_sv_knob, true);

	/* Hue slider: a rainbow made of 6 gradients with a knob that is taller than the bar. */
	prv_picker_hue = lv_obj_create(prv_picker);
	lv_obj_remove_style_all(prv_picker_hue);
	lv_obj_set_size(prv_picker_hue, PRV_PICKER_W + PRV_HUE_KNOB_SIZE, PRV_HUE_KNOB_SIZE);
	lv_obj_set_scrollable(prv_picker_hue, false);
	lv_obj_add_event_cb(prv_picker_hue, prv_hue_cb, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(prv_picker_hue, prv_hue_cb, LV_EVENT_PRESSING, NULL);

	lv_obj_t* rainbow = lv_obj_create(prv_picker_hue);
	lv_obj_remove_style_all(rainbow);
	lv_obj_set_pos(rainbow, PRV_HUE_KNOB_SIZE / 2, (PRV_HUE_KNOB_SIZE - PRV_HUE_H) / 2);
	lv_obj_set_size(rainbow, PRV_PICKER_W, PRV_HUE_H);
	lv_obj_set_style_radius(rainbow, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_clip_corner(rainbow, true, 0);
	lv_obj_set_flex_flow(rainbow, LV_FLEX_FLOW_ROW);
	lv_obj_set_scrollable(rainbow, false);
	lv_obj_set_clickable(rainbow, false);
	for (uint32_t i = 0; i < PRV_HUE_SEGMENTS; i++)
	{
		lv_obj_t* seg = lv_obj_create(rainbow);
		lv_obj_remove_style_all(seg);
		lv_obj_set_height(seg, PRV_HUE_H);
		lv_obj_set_flex_grow(seg, 1);
		lv_obj_set_style_bg_opa(seg, LV_OPA_COVER, 0);
		lv_obj_set_style_bg_color(seg, lv_color_hsv_to_rgb((uint16_t)(i * 60), 100, 100), 0);
		lv_obj_set_style_bg_grad_color(seg, lv_color_hsv_to_rgb((uint16_t)((i + 1) * 60 % 360), 100, 100), 0);
		lv_obj_set_style_bg_grad_dir(seg, LV_GRAD_DIR_HOR, 0);
		lv_obj_set_clickable(seg, false);
	}

	prv_picker_hue_knob = lv_obj_create(prv_picker_hue);
	lv_obj_remove_style_all(prv_picker_hue_knob);
	lv_obj_set_size(prv_picker_hue_knob, PRV_HUE_KNOB_SIZE, PRV_HUE_KNOB_SIZE);
	lv_obj_set_style_radius(prv_picker_hue_knob, LV_RADIUS_CIRCLE, 0);
	lv_obj_set_style_bg_opa(prv_picker_hue_knob, LV_OPA_COVER, 0);
	lv_obj_set_style_border_width(prv_picker_hue_knob, 4, 0);
	lv_obj_set_style_border_color(prv_picker_hue_knob, lv_color_hex(UI_COLOR_WHITE), 0);
	lv_obj_set_clickable(prv_picker_hue_knob, false);
	lv_obj_set_floating(prv_picker_hue_knob, true);

	/* R, G, B text boxes (decimal 0 - 255, the number pad has no hex keys). */
	lv_obj_t* rgb_row = lv_obj_create(prv_picker);
	lv_obj_remove_style_all(rgb_row);
	lv_obj_set_size(rgb_row, PRV_PICKER_W, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(rgb_row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(rgb_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_scrollable(rgb_row, false);
	const char* const channel_names[3] = { "R", "G", "B" };
	for (uint32_t i = 0; i < 3; i++)
	{
		lv_obj_t* lbl = lv_label_create(rgb_row);
		lv_label_set_text(lbl, channel_names[i]);
		lv_obj_set_style_text_font(lbl, UI_STYLES_FONT_LABEL, 0);
		lv_obj_set_style_text_color(lbl, lv_color_hex(UI_COLOR_WHITE), 0);
		lv_obj_set_style_text_opa(lbl, PRV_TEXT_DIM_OPA, 0);

		lv_obj_t* ta = prv_create_number_ta(rgb_row);
		prv_picker_rgb_ta[i] = ta;
		lv_obj_set_width(ta, PRV_RGB_TA_W);
		lv_obj_set_style_pad_left(ta, 14, 0);
		lv_obj_set_style_pad_right(ta, 8, 0);
	}

	/* Cancel / Done. */
	lv_obj_t* btn_row = lv_obj_create(prv_picker);
	lv_obj_remove_style_all(btn_row);
	lv_obj_set_size(btn_row, PRV_PICKER_W, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_scrollable(btn_row, false);

	lv_obj_t* btn = prv_create_action_btn(btn_row, "Cancel", false);
	lv_obj_set_width(btn, PRV_PICKER_BTN_W);
	lv_obj_set_style_margin_top(btn, 0, 0);
	lv_obj_add_event_cb(btn, prv_picker_cancel_cb, LV_EVENT_CLICKED, NULL);

	btn = prv_create_action_btn(btn_row, "Done", true);
	lv_obj_set_width(btn, PRV_PICKER_BTN_W);
	lv_obj_set_style_margin_top(btn, 0, 0);
	lv_obj_add_event_cb(btn, prv_picker_done_cb, LV_EVENT_CLICKED, NULL);

	prv_picker_apply_rgb(*prv_color_field(item));
	prv_picker_refresh(true);
}

static void prv_picker_close(void)
{
	if (!prv_picker_active)
	{
		return;
	}
	prv_picker_active = false;
	lv_obj_set_hidden(prv_picker, true);

	/*
	 * The Done/Cancel button is a child of the picker, can't delete it from its own event -> defer.
	 * The picker is let go of here so that it can't be confused with a new picker if one is created before the delete runs.
	 */
	lv_obj_t* picker = prv_picker;
	lv_obj_remove_event_cb(picker, prv_picker_delete_cb);
	prv_picker_reset();
	lv_async_call(prv_picker_delete_async, picker);
}

/** While the number pad is up the SV area and the hue slider are hidden so the R, G, B boxes are above the pad. */
static void prv_picker_set_pad_mode(bool en)
{
	if (!prv_picker_active)
	{
		return;
	}
	lv_obj_set_hidden(prv_picker_sv_row, en);
	lv_obj_set_hidden(prv_picker_hue, en);
	lv_obj_set_hidden(prv_picker_pill, !en);
}

static void prv_picker_apply_hsv(void)
{
	prv_pick_rgb = lv_color_to_u32(lv_color_hsv_to_rgb(prv_pick_h, prv_pick_s, prv_pick_v)) & 0xFFFFFF;
	prv_picker_refresh(true);
}

static void prv_picker_apply_rgb(uint32_t rgb)
{
	prv_pick_rgb = rgb & 0xFFFFFF;
	lv_color_hsv_t hsv = lv_color_rgb_to_hsv((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
	/* The hue is meaningless for gray and black, keep the one that was there so the slider doesn't jump to red. */
	if (hsv.s != 0 && hsv.v != 0)
	{
		prv_pick_h = LV_MIN(hsv.h, PRV_HUE_MAX);
	}
	prv_pick_s = hsv.s;
	prv_pick_v = hsv.v;
}

static void prv_picker_refresh(bool update_tas)
{
	lv_color_t color = lv_color_hex(prv_pick_rgb);
	lv_color_t pure_hue = lv_color_hsv_to_rgb(prv_pick_h, 100, 100);

	lv_obj_set_style_bg_color(prv_picker_swatch, color, 0);
	lv_obj_set_style_bg_color(prv_picker_pill, color, 0);
	lv_obj_set_style_bg_grad_color(prv_picker_sv_base, pure_hue, 0);
	lv_obj_set_style_bg_color(prv_picker_hue_knob, pure_hue, 0);

	int32_t sv_x = (int32_t)prv_pick_s * (PRV_SV_W - 1) / 100;
	int32_t sv_y = (100 - (int32_t)prv_pick_v) * (PRV_SV_H - 1) / 100;
	lv_obj_set_pos(prv_picker_sv_knob, sv_x, sv_y);		/* The touch area has a margin of half a knob. */

	int32_t hue_x = (int32_t)prv_pick_h * (PRV_PICKER_W - 1) / PRV_HUE_MAX;
	lv_obj_set_pos(prv_picker_hue_knob, hue_x, 0);

	if (update_tas)
	{
		prv_set_ta_value(prv_picker_rgb_ta[0], (prv_pick_rgb >> 16) & 0xFF);
		prv_set_ta_value(prv_picker_rgb_ta[1], (prv_pick_rgb >> 8) & 0xFF);
		prv_set_ta_value(prv_picker_rgb_ta[2], prv_pick_rgb & 0xFF);
	}
}

/** Reads the R, G, B boxes, an empty box keeps its old value and anything above 255 becomes 255. */
static void prv_picker_commit_rgb(void)
{
	uint32_t channels[3] = { (prv_pick_rgb >> 16) & 0xFF, (prv_pick_rgb >> 8) & 0xFF, prv_pick_rgb & 0xFF };
	for (uint32_t i = 0; i < 3; i++)
	{
		const char* txt = lv_textarea_get_text(prv_picker_rgb_ta[i]);
		if (txt != NULL && txt[0] != '\0')
		{
			channels[i] = LV_MIN((uint32_t)strtoul(txt, NULL, 10), (uint32_t)PRV_RGB_MAX);
		}
	}
	prv_picker_apply_rgb((channels[0] << 16) | (channels[1] << 8) | channels[2]);
	prv_picker_refresh(true);
}

/** Where the active pointer is inside obj, clamped to obj. */
static void prv_picker_touch_in_obj(lv_obj_t* obj, int32_t* x, int32_t* y)
{
	lv_point_t p;
	lv_indev_get_point(lv_indev_active(), &p);
	lv_area_t a;
	lv_obj_get_coords(obj, &a);
	*x = LV_CLAMP(0, p.x - a.x1, lv_area_get_width(&a) - 1);
	*y = LV_CLAMP(0, p.y - a.y1, lv_area_get_height(&a) - 1);
}

/**********		EVENT CALLBACKS		**********/
static void prv_scr_delete_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_pad_kb != NULL)
	{
		prv_pad_kb = NULL;
		ui_helpers_delete_number_pad();
	}
	prv_pad_open = false;
	prv_pad_ta = NULL;
	prv_picker_active = false;
	prv_scr = NULL;
	prv_list = NULL;
	prv_indicator_dd = NULL;
	for (uint32_t i = 0; i < PRV_FONT_ITEM_COUNT; i++)
	{
		prv_font_name_dd[i] = NULL;
		prv_font_size_dd[i] = NULL;
	}
	for (uint32_t i = 0; i < PRV_COLOR_ITEM_COUNT; i++)
	{
		prv_color_btn[i] = NULL;
	}
	for (uint32_t i = 0; i < PRV_INDIC_ROW_COUNT; i++)
	{
		prv_indic_section_row[i] = NULL;
		prv_indic_sliders[i] = NULL;
	}
	for (uint32_t i = 0; i < 9; i++) {
        if (prv_font_previews[i]) cg_fonts_delete_font(prv_font_previews[i]);
        prv_font_previews[i] = NULL;
    }
	prv_style = NULL;
	prv_cbs = NULL;
}

/* Draw the existing LVGL dropdown options in their respective typefaces.
 * LVGL stores options as one multiline label, so a style alone cannot change
 * the font of individual lines. The dropdown still handles selection/scrolling. */
static void prv_font_list_draw_cb(lv_event_t* e)
{
    lv_obj_t* list = lv_event_get_current_target(e);
    lv_obj_t* dd = lv_event_get_user_data(e);
    lv_obj_t* label = lv_obj_get_child(list, 0);
    if (label == NULL) return;

    lv_area_t area;
    lv_obj_get_coords(label, &area);
    const lv_font_t* base = lv_obj_get_style_text_font(label, 0);
    int32_t pitch = lv_font_get_line_height(base) + lv_obj_get_style_text_line_space(label, 0);
    uint32_t count = lv_dropdown_get_option_count(dd);
    lv_layer_t* layer = lv_event_get_layer(e);
    for (uint32_t i = 0; i < count; i++) {
        char text[64];
        const char* options = lv_dropdown_get_options(dd);
        for (uint32_t j = 0; j < i && options && *options; j++) {
            options = strchr(options, '\n');
            if (options) options++;
        }
        if (options == NULL || !*options) break;
        uint32_t len = 0;
        while (options[len] && options[len] != '\n' && len < sizeof(text) - 1) len++;
        memcpy(text, options, len);
        text[len] = '\0';
        const lv_font_t* font = i < 9 && prv_font_previews[i] ? prv_font_previews[i] : base;
        lv_draw_label_dsc_t dsc;
        lv_draw_label_dsc_init(&dsc);
        dsc.font = font;
        dsc.color = lv_obj_get_style_text_color(label, 0);
        dsc.text = text;
        dsc.text_local = true;
        lv_area_t line = { area.x1, area.y1 + (int32_t)i * pitch,
                           area.x2, area.y1 + (int32_t)i * pitch + pitch - 1 };
        lv_draw_label(layer, &dsc, &line);
    }
}

static void prv_font_dd_cb(lv_event_t* e)
{
	/* 
	* Update all the font fields in prv_style, delete the old font objects,
	* create new font objects.
	* */
	lv_obj_t* dd = lv_event_get_target(e);
	lv_dropdown_set_text(dd, NULL);		//Calling this incase the text was currently set to " ".
	lv_font_t* old_fonts[PRV_FONT_ITEM_COUNT];
	const lv_font_t** fonts[PRV_FONT_ITEM_COUNT] = { &prv_style->data_font, &prv_style->desc_font, &prv_style->tick_font };
	uint8_t* font_sizes[PRV_FONT_ITEM_COUNT] = { &prv_style->data_font_size, &prv_style->desc_font_size, &prv_style->tick_font_size };
	char* font_names[PRV_FONT_ITEM_COUNT] = { prv_style->data_font_name, prv_style->desc_font_name, prv_style->tick_font_name };
	
	const uint8_t name_buf_size = 30;		//Sized to match the size of PRV_FONT_NAME_STRLEN in ui_gauges.c.
	char* name = (char*)lv_malloc(name_buf_size);	

	for (uint8_t i = 0; i < PRV_FONT_ITEM_COUNT; i++)
	{
		if (name != NULL)
		{
			lv_dropdown_get_selected_str(prv_font_name_dd[i], name, name_buf_size);
		}
		uint8_t size = lv_dropdown_get_selected(prv_font_size_dd[i]) + 9;	//Get the font size from the dropdown.
		if (*fonts[i] != NULL)
		{
			cg_fonts_delete_font(*fonts[i]);
		}
		

		/* Make sure we can create the new font. */
		lv_font_t* temp_font = cg_fonts_get_builtin_font(name, size);
		if (temp_font != NULL)
		{
			*fonts[i] = temp_font;
			*font_sizes[i] = size;
			strcpy(font_names[i], name);	//TODO: Make safer, stm32cube ide string.h doesnt have strcpy_s.
		}
	}
	if (name != NULL)
	{
		lv_free(name);
	}
}

static void prv_picker_reset(void)
{
	prv_picker_active = false;
	prv_picker = NULL;
	prv_picker_pill = NULL;
	prv_picker_sv_row = NULL;
	prv_picker_swatch = NULL;
	prv_picker_sv = NULL;
	prv_picker_sv_base = NULL;
	prv_picker_sv_knob = NULL;
	prv_picker_hue = NULL;
	prv_picker_hue_knob = NULL;
	for (uint32_t i = 0; i < 3; i++)
	{
		prv_picker_rgb_ta[i] = NULL;
	}
}

/** The picker is deleted together with the screen. */
static void prv_picker_delete_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_picker_reset();
}

static void prv_picker_delete_async(void* picker)
{
	if (!lv_obj_is_valid((lv_obj_t*)picker))
	{
		return;
	}
	/*
	 * The button that was pressed to close the picker has the focus. When it is deleted lvgl moves the
	 * focus to the previous object of the group, which is one of the numeric text areas, and that must
	 * not open the number pad.
	 */
	prv_ignore_focus = true;
	lv_obj_delete((lv_obj_t*)picker);
	prv_ignore_focus = false;
}

static void prv_pad_close_async(void* unused)
{
	LV_UNUSED(unused);
	if (!prv_pad_open && prv_pad_kb != NULL)    /* Could have been re-opened or deleted before this ran. */
	{
		prv_pad_kb = NULL;
		ui_helpers_delete_number_pad();
	}
}

static void prv_picker_mode_timer_cb(lv_timer_t* timer)
{
	LV_UNUSED(timer);
	if (!prv_pad_open)
	{
		prv_picker_set_pad_mode(false);
	}
}

static void prv_ta_cb(lv_event_t* e)
{
	lv_obj_t* ta = lv_event_get_target(e);
	if (prv_scr == NULL || prv_style == NULL)	/* The screen is being deleted, the group is moving the focus around. */
	{
		return;
	}
	switch (lv_event_get_code(e))
	{
		case LV_EVENT_CLICKED:
			prv_open_pad(ta);
			break;
		case LV_EVENT_FOCUSED:
			if (!prv_ignore_focus)
			{
				prv_open_pad(ta);
			}
			break;
		case LV_EVENT_READY:        /* OK key on the number pad */
		case LV_EVENT_CANCEL:
		case LV_EVENT_DEFOCUSED:    /* tapped somewhere else */
			prv_commit_ta(ta);
			prv_close_pad();
			break;
		default:
			break;
	}
}



static void prv_color_btn_cb(lv_event_t* e)
{
	uint32_t item = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
	if (prv_picker_active || item >= PRV_COLOR_ITEM_COUNT)
	{
		return;
	}
	if (prv_pad_open)
	{
		prv_commit_ta(prv_pad_ta);
		prv_close_pad();
	}
	prv_picker_create((prv_color_item_t)item);
}

static void prv_indicator_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_style->indicator = (ui_gauges_indicator_t)lv_dropdown_get_selected(prv_indicator_dd);
	prv_update_indicator_rows();
	prv_notify_style_changed();
}

static void prv_indic_slider_event_cb(lv_event_t* e)
{
	lv_event_code_t code = lv_event_get_code(e);
	if (code == LV_EVENT_VALUE_CHANGED)
	{
		for (uint8_t i = 0; i < PRV_INDIC_ROW_COUNT; i++)
		{
			/* Get the slider value. */
			uint8_t val = lv_slider_get_value(prv_indic_sliders[i]);

			/* Update the label in the user data of the slider. */
			prv_set_indic_slider(i, val);
		}
	}
}

static void prv_preview_btn_cb(lv_event_t* e)
{
	uint8_t num_gauges = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
	if (num_gauges < 1 || num_gauges > 4)
	{
		return;
	}
	if (prv_pad_open)
	{
		prv_commit_ta(prv_pad_ta);
		prv_close_pad();
	}

	/* ui_gauges only keeps a pointer to the style, so this makes sure it's the one being edited. */
	ui_gauges_init(prv_style);
	ui_gauges_set_gauge_single_clicked_cb(prv_preview_closed_cb);
	ui_gauges_set_number_of_gauges(num_gauges);
	for (uint8_t i = 0; i < num_gauges; i++)
	{
		const prv_preview_gauge_t* g = &prv_preview_gauges[i];
		ui_gauges_create_gauge(g->name, g->units, g->min, g->max, i);
		ui_gauges_set_gauge_value(g->value, i);
	}
	ui_load_gauge_screen();
}

/** The preview was pressed, ui_gauges already cleaned its screen. */
static void prv_preview_closed_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_scr == NULL)
	{
		return;
	}
	if (lv_screen_active() != prv_scr)
	{
		lv_screen_load(prv_scr);
	}
	if (prv_cbs != NULL && prv_cbs->preview_closed != NULL)
	{
		prv_cbs->preview_closed();
	}
}

static void prv_back_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_pad_open)
	{
		prv_commit_ta(prv_pad_ta);
		prv_close_pad();
	}
	if (prv_cbs != NULL && prv_cbs->back != NULL)
	{
		prv_cbs->back();
		/* The back callback loaded another screen, this one isn't needed anymore. Deleting it also resets the statics. */
		lv_obj_delete_async(prv_scr);
	}

}

static void prv_sv_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	int32_t x;
	int32_t y;
	prv_picker_touch_in_obj(prv_picker_sv, &x, &y);
	x = LV_CLAMP(0, x - PRV_SV_KNOB_SIZE / 2, PRV_SV_W - 1);
	y = LV_CLAMP(0, y - PRV_SV_KNOB_SIZE / 2, PRV_SV_H - 1);
	prv_pick_s = (uint8_t)(x * 100 / (PRV_SV_W - 1));
	prv_pick_v = (uint8_t)(100 - y * 100 / (PRV_SV_H - 1));
	prv_picker_apply_hsv();
}

static void prv_hue_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	int32_t x;
	int32_t y;
	prv_picker_touch_in_obj(prv_picker_hue, &x, &y);
	x = LV_CLAMP(0, x - PRV_HUE_KNOB_SIZE / 2, PRV_PICKER_W - 1);
	prv_pick_h = (uint16_t)(x * PRV_HUE_MAX / (PRV_PICKER_W - 1));
	prv_picker_apply_hsv();
}

static void prv_picker_done_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	prv_picker_commit_rgb();		/* Pick up whatever is in the boxes, even if the pad was still open. */
	if (prv_pad_open)
	{
		prv_close_pad();
	}
	*prv_color_field(prv_picker_item) = prv_pick_rgb;
	prv_update_color_btn(prv_picker_item);
	prv_picker_close();
	prv_notify_style_changed();
}

static void prv_picker_cancel_cb(lv_event_t* e)
{
	LV_UNUSED(e);
	if (prv_pad_open)
	{
		prv_close_pad();
	}
	prv_picker_close();
}

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
lv_obj_t* ui_gauge_style_editor_create(ui_gauges_style_t* style, const ui_gauge_style_editor_cb_t* cbs)
{
	if (prv_scr != NULL)
	{
		return prv_scr;
	}
	if (style == NULL)
	{
		return NULL;
	}
	prv_init_styles();
    if (prv_font_previews[0] == NULL) {
        const char* names[] = { "Default", "Museo Bold", "Museo Moderno", "Orbitron",
                                "Space Grotesk", "Press Start", "Digital Italic", "Roboto", "Sansation" };
        for (uint32_t i = 0; i < 9; i++)
            prv_font_previews[i] = cg_fonts_get_builtin_font(names[i], 20);
    }
	prv_style = style;
	prv_cbs = cbs;
	prv_sanitize_style();

	/* Screen */
	prv_scr = lv_obj_create(NULL);
	lv_obj_set_style_bg_color(prv_scr, lv_color_hex(UI_COLOR_BLACK), 0);
	lv_obj_set_style_bg_opa(prv_scr, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(prv_scr, false);
	lv_obj_add_event_cb(prv_scr, prv_scr_delete_cb, LV_EVENT_DELETE, NULL);

	/* Scrolling column */
	prv_list = lv_obj_create(prv_scr);
	lv_obj_remove_style_all(prv_list);
	lv_obj_set_size(prv_list, PRV_SCR_SIZE, PRV_SCR_SIZE);
	lv_obj_set_flex_flow(prv_list, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(prv_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_top(prv_list, PRV_PAD_TOP, 0);
	lv_obj_set_style_pad_bottom(prv_list, PRV_PAD_BOTTOM, 0);
	lv_obj_set_style_pad_row(prv_list, 0, 0);
	lv_obj_set_scroll_dir(prv_list, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(prv_list, LV_SCROLLBAR_MODE_OFF);
	lv_obj_set_style_text_color(prv_list, lv_color_hex(UI_COLOR_WHITE), 0);

	prv_create_header(prv_list);
	prv_create_back(prv_list);
	prv_create_preview(prv_list);
	prv_create_fonts(prv_list);
	prv_create_colors(prv_list);
	prv_create_indicator(prv_list);

	prv_refresh_widgets();

	lv_obj_update_layout(prv_scr);
	return prv_scr;
}

void ui_gauge_style_editor_refresh()
{
	if (prv_scr == NULL || prv_style == NULL)
	{
		return;
	}
	prv_sanitize_style();
	prv_refresh_widgets();
}

void ui_gauge_style_editor_add_font_name(const char* name)
{
	if (name == NULL)
	{
		return;
	}
	for (uint32_t i = 0; i < PRV_FONT_ITEM_COUNT; i++)
	{
		if (prv_font_name_dd[i] != NULL)
		{
			lv_dropdown_add_option(prv_font_name_dd[i], name, LV_DROPDOWN_POS_LAST);
		}
	}
}

void ui_gauge_style_editor_add_font_size(const char* size)
{
	if (size == NULL)
	{
		return;
	}
	for (uint32_t i = 0; i < PRV_FONT_ITEM_COUNT; i++)
	{
		if (prv_font_size_dd[i] != NULL)
		{
			lv_dropdown_add_option(prv_font_size_dd[i], size, LV_DROPDOWN_POS_LAST);
		}
	}
}
