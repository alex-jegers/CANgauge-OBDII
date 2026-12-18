/**
 * @file ui_gauge_style_editor.h
 * @brief Screen for customizing the appearance of the gauges made with
 * ui_gauges. The screen edits a ui_gauges_style_t in place (LVGL v9, 480x480
 * round LCD, 228 ppi).
 *
 * Sections: Preview, Fonts, Colors, Indicator.
 *  - Fonts are picked from dropdowns. The list of selectable fonts is the
 *    lv_font_montserrat_xx fonts and the CG fonts that are enabled in
 *    cg_fonts.h. To add a font to the list see the font table at the top of
 *    ui_gauge_style_editor.c.
 *  - Colors are picked with a touch and drag hue slider + saturation/value
 *    area, or typed in as decimal R, G, B values (0 - 255) on the number pad.
 *  - Numeric values (needle start/end, indicator width) are limited by the
 *    UI_GAUGE_STYLE_EDITOR_..._MIN/MAX defines below.
 *  - The Preview buttons load a gauge screen with 1, 2, 3 or 4 gauges using
 *    the ui_gauges API. Pressing the preview gauge screen returns here.
 *
 * Usage:
 * @code
 *     static ui_gauges_style_t gauge_style = { ... };      //Same struct that was passed to ui_gauges_init().
 *     static const ui_gauge_style_editor_cb_t cbs = {
 *         .style_changed  = app_save_gauge_style,
 *         .back           = app_load_settings_screen,      //Must load a different screen.
 *         .preview_closed = app_restore_gauge_cbs,
 *     };
 *     lv_obj_t* scr = ui_gauge_style_editor_create(&gauge_style, &cbs);
 *     lv_screen_load(scr);
 * @endcode
 */
#ifndef _UI_GAUGE_STYLE_EDITOR_H_
#define _UI_GAUGE_STYLE_EDITOR_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "lvgl.h"
#include "ui_gauges.h"
#include <stdbool.h>
#include <stdint.h>

/**********     DEFINES      **********/
/**
 * @name Limits for the numeric style values
 * Edit these to change how far the user can push each value. The needle
 * start has to stay below the needle end, see
 * #UI_GAUGE_STYLE_EDITOR_NEEDLE_MIN_LENGTH.
 * @{
 */
#define UI_GAUGE_STYLE_EDITOR_NEEDLE_START_MIN		20		/**< Smallest needle start (px from the center of the screen). */
#define UI_GAUGE_STYLE_EDITOR_NEEDLE_START_MAX		200		/**< Largest needle start (px from the center of the screen). */
#define UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MIN		40		/**< Smallest needle end (px from the center of the screen). */
#define UI_GAUGE_STYLE_EDITOR_NEEDLE_END_MAX		230		/**< Largest needle end (px from the center of the screen). */
#define UI_GAUGE_STYLE_EDITOR_NEEDLE_MIN_LENGTH		10		/**< Minimum distance (px) the needle end has to be past the needle start. */
#define UI_GAUGE_STYLE_EDITOR_INDICATOR_WIDTH_MIN	2		/**< Smallest needle/arc width (px). */
#define UI_GAUGE_STYLE_EDITOR_INDICATOR_WIDTH_MAX	40		/**< Largest needle/arc width (px). */
/** @} */

/**********     TYPEDEFS         **********/
/**
 * @brief Application hooks for the style editor. Any member may be NULL.
 */
typedef struct
{
	/**
	 * @brief Called after any value in the style was changed by the user
	 * (font selected, color accepted, number committed, indicator changed).
	 * A good place to save the style to non-volatile memory.
	 */
	void (*style_changed)();

	/**
	 * @brief Called when the back button is pressed. The callback has to load
	 * another screen (i.e. lv_screen_load()), the editor screen is deleted
	 * right after this returns.
	 */
	void (*back)();

	/**
	 * @brief Called after the user closes a gauge preview and the editor
	 * screen has been loaded again. The preview replaces the single clicked
	 * callback of ui_gauges, use this to set the application's callback back.
	 */
	void (*preview_closed)();
} ui_gauge_style_editor_cb_t;

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * @brief Builds the style editor screen. The screen is not loaded, load it
 * with lv_screen_load(). Only one editor can exist at a time, if the editor
 * already exists the existing screen is returned.
 * @param style The style to edit. It is edited in place and has to remain
 * static. Pass the same struct that was given to ui_gauges_init() so the
 * gauges see the changes. Values outside of the UI_GAUGE_STYLE_EDITOR_..._MIN/MAX
 * limits are clamped.
 * @param cbs The application hooks. Has to remain valid for the lifetime of
 * the screen (make it static/const). May be NULL.
 * @return The new screen object.
 */
lv_obj_t* ui_gauge_style_editor_create(ui_gauges_style_t* style, const ui_gauge_style_editor_cb_t* cbs);

/**
 * @brief Refreshes every widget from the style, i.e. after the style was
 * changed or loaded from a file while the editor exists. Does nothing if the
 * editor does not exist.
 */
void ui_gauge_style_editor_refresh();

/**
 * @brief Adds a font name to the name dropdown of the Data, Description and
 * Ticks fonts. The text is copied. Only works while the editor exists, so call
 * it after ui_gauge_style_editor_create() (the dropdowns start empty).
 * Selecting an item does not change the style yet.
 * @param name Text of the new item (i.e. "Orbitron").
 */
void ui_gauge_style_editor_add_font_name(const char* name);

/**
 * @brief Adds a font size to the size dropdown of the Data, Description and
 * Ticks fonts. The text is copied. Only works while the editor exists, so call
 * it after ui_gauge_style_editor_create() (the dropdowns start empty).
 * Selecting an item does not change the style yet.
 * @param size Text of the new item (i.e. "24").
 */
void ui_gauge_style_editor_add_font_size(const char* size);

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_UI_GAUGE_STYLE_EDITOR_H_
