/**
 * @file settings_screen.h
 * @brief CANgauge settings screen (LVGL v9, 480x480 round LCD, 228 ppi).
 *
 * Usage:
 *     static const settings_screen_cbs_t cbs = {
 *         .brightness_changed   = app_set_brightness,
 *         .unit_changed         = app_set_unit,
 *         .log_period_changed   = app_set_log_period,
 *         .data_transfer        = app_start_data_transfer,
 *         .calibrate_auto_on_off= app_run_auto_on_off_cal,
 *         .update_firmware      = app_enter_bootloader,
 *         .restore_defaults     = app_restore_defaults,
 *     };
 *     settings_screen_values_t vals = app_get_settings();
 *     lv_obj_t* scr = settings_screen_create(&vals, &cbs);
 *     lv_screen_load_anim(scr, LV_SCR_LOAD_ANIM_FADE_IN, 200, 0, true);
 */
#ifndef _SETTINGS_SCREEN_H_
#define _SETTINGS_SCREEN_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "lvgl.h"
#include <stdint.h>

/**********     DEFINES      **********/
#define SETTINGS_BRIGHTNESS_MIN         0       /* % - never let the user black out the screen. */
#define SETTINGS_BRIGHTNESS_MAX         100     /* % */
#define SETTINGS_LOG_PERIOD_MIN_MS      10
#define SETTINGS_LOG_PERIOD_MAX_MS      60000
#define SETTINGS_LOG_PERIOD_MAX_DIGITS  5

/**********     TYPEDEFS         **********/
typedef enum
{
	SETTINGS_PRESSURE_PSI = 0,
	SETTINGS_PRESSURE_KPA,
	SETTINGS_PRESSURE_BAR,
} settings_pressure_unit_t;

typedef enum
{
	SETTINGS_TEMP_F = 0,
	SETTINGS_TEMP_C,
} settings_temp_unit_t;

typedef enum
{
	SETTINGS_SPEED_MPH = 0,
	SETTINGS_SPEED_KPH,
} settings_speed_unit_t;

typedef enum
{
	SETTINGS_TORQUE_LBFT = 0,
	SETTINGS_TORQUE_NM,
} settings_torque_unit_t;

/** Which unit dropdown changed (passed to unit_changed). */
typedef enum
{
	SETTINGS_UNIT_PRESSURE = 0,
	SETTINGS_UNIT_TEMPERATURE,
	SETTINGS_UNIT_SPEED,
	SETTINGS_UNIT_TORQUE,
	SETTINGS_UNIT_COUNT,
} settings_unit_kind_t;

/** Initial values shown on the screen. */
typedef struct
{
	uint8_t                  brightness_pct;     /* SETTINGS_BRIGHTNESS_MIN..MAX */
	settings_pressure_unit_t pressure_unit;
	settings_temp_unit_t     temp_unit;
	settings_speed_unit_t    speed_unit;
	settings_torque_unit_t   torque_unit;
	uint32_t                 log_period_ms;
} ui_settings_screen_values_t;

/**
 * Application hooks. Any member may be NULL.
 * The action callbacks (calibrate, firmware, restore) are only called after
 * the user confirms in a message box; data_transfer is called immediately.
 */
typedef struct
{
	void (*brightness_changed)(uint8_t pct);                       	//Live while dragging.
	void (*brightness_slider_released)();						//Triggered when the slider is released.
	void (*unit_changed)();	// unit = the matching settings_*_unit_t.
	void (*log_period_changed)();                 // Already clamped to MIN..MAX.
	void (*data_transfer_start)();
	void (*data_transfer_stop)();
	void (*calibrate_auto_on_off)();
	void (*update_firmware)();
	void (*restore_defaults)();
	void (*refresh)();
	void (*edit_gauge)();
} ui_settings_screen_cb_t;

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * Build the settings screen. Returns the new screen object (not loaded).
 * cbs must stay valid for the lifetime of the screen (make it static/const).
 */
lv_obj_t* ui_settings_screen_create(lv_obj_t* parent, const ui_settings_screen_cb_t* cbs);

/** Refresh every widget from values (e.g. after restore defaults). */
void ui_settings_screen_set_values(const ui_settings_screen_values_t* values);

ui_settings_screen_values_t* settings_scr_get_values();

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_SETTINGS_SCREEN_H_
