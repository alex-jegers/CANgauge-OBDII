/**********     INCLUDES        **********/
#include "loading_scr.h"

#include "applications.h"
#include "ui/ui_settings_screen.h"
#include "ui/ui_graph.h"
#include "ui/ui_loading_scr.h"
#include "ui/ui_parent.h"
#include "ui/ui_styles.h"
#include "ui/ui_gauges.h"
#include "ui/ui_gauge_style_editor.h"
#include "cangauge.h"   //All the kernel files.

#include "version.h"
#include <stdio.h>
#include "ui/ui_checkboxes.h"

/**********     TYPEDEFS         **********/

/**********     DEFINES         **********/
#define PRV_CG_OBD_INIT_TIMER_DURATION_MS          3000
#define PRV_LOADING_SCREEN_TEXT		"Visit our website for the latest software updates:\nwww.can-gauge.com\n\n"


/**********		EXTERNAL VARIABLE DEFINITIONS		**********/

/**********		STATIC VARIABLES		**********/
static TaskHandle_t prv_cg_obd_init_task_handle = NULL;
static TimerHandle_t prv_cg_obd_init_timer = NULL;

/**********		STATIC FUNCTION DECLRATIONS		**********/
static void prv_cg_obd_init_task(void* args);

/* This is all stuff for the settings screen. */
static void prv_brightness_slider_handler(uint8_t pct);		//Handler for the brightness slider being changed.
static void prv_edit_gauges_cb();							//Called when the edit gauges button is pressed.
static void prv_settings_changed_handler();					//Handler for the following: Brightness slider released, any uints dropdown changed, the keypad being closed after editing the data log rate TA.
static void prv_data_trsnf_start_handler();
static void prv_data_trsnf_stop_handler();
static void prv_auto_on_th_btn_handler(lv_event_t* e);		//Handler for the auto on threshold button.
static void prv_restore_defaults_btn_cb(lv_event_t* e);	    //Handler for the restore defaults button being pressed. Write the default VIN file and system info.
static void prv_refresh_btn_cb(lv_event_t* e);			    //Handler for the refresh button being pressed. Just triggers a SW reset.
static void prv_save_on_off_thresholds_to_eeprom();			//What the function says.
static void prv_get_on_off_thresholds_from_eeprom();
static void prv_get_settings_scr_values_from_eeprom();		//Updates the brightness slider position and unit drop down boxes with the values saved in eeprom.
static void prv_update_units();							    //Updates the units for the gauges based on what's in the config file.
static void prv_file_saved_cb(FRESULT res);					//Callback from filesys for when the file save for the settings UI completes.

/* For the gauge editor screen. */
static void prv_gauge_editor_back_cb();

static void prv_low_power_mode_cb();                        //Call back for when the device is entering low power mode.

static void prv_cg_obd_init_timer_cb(TimerHandle_t timer);  //Just a 3ish second timer to make sure the loading screen has been displayed for long enough.

/**********		STATIC FUNCTION DEFINITIONS		**********/
static void prv_cg_obd_init_task(void* args)
{
	//Starts a timer so the loading screen stays on for a time of PRV_CG_OBD_INIT_TIMER_DURATION_MS even if the init function finishes first.
	prv_cg_obd_init_timer = xTimerCreate("CG_OBD_INIT", pdMS_TO_TICKS(PRV_CG_OBD_INIT_TIMER_DURATION_MS), pdFALSE, NULL, prv_cg_obd_init_timer_cb);

	/* Start the CAN receiver task. */
	assert( can_obd_run() == pdPASS );

	/* Start a timer to make sure the loading screen stays visible for a certain amt of time. */
	if (prv_cg_obd_init_timer != NULL)
	{
		xTimerStart(prv_cg_obd_init_timer, 0);
	}

    /*
     * Try to initialize the EEPROM file system,
     * if it doesnt exist try to create it.
     */
    if (sys_mem_init_eeprom_fs() != FR_OK)
	{
		if (sys_mem_create_eeprom_fs() != FR_OK)
		{
			//EEPROM error.
		}
	}

    /* Check if the /dev/ directory exists and create it if not. */
	FILINFO fno;
	FRESULT res = f_stat(FILE_MNGR_DEVICE_SETTINGS_DIR, &fno);
	if (res == FR_NO_PATH || res == FR_NO_FILE)
	{
		res = f_mkdir(FILE_MNGR_DEVICE_SETTINGS_DIR);
	}
	if (res != FR_OK)
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("ERROR: File sys error in prv_cg_obd_init_task.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
	}

    /* Check if the config file exists, if it
        doesn't, create one.
    */
	if (file_mngr_config_file_exists() != FR_OK)
	{
		if (file_mngr_create_default_config_file() != FR_OK)
		{
			//EEPROM error.
			sys_mem_create_eeprom_fs();
			file_mngr_create_default_config_file();
		}
	}

	/* Load the UI. */
	/* Get the parent object to pass to the sub-module UIs. */
	lv_obj_t* parent = ui_parent_init();

	/* Call this first so it appears in the first slot of the parent screen. */
	ui_checkboxes_init(parent);

	/* Assign the function callbacks for the settings screen and start that up next. */
	static ui_settings_screen_cb_t cbs;
	cbs.brightness_changed = prv_brightness_slider_handler;
	cbs.brightness_slider_released = prv_settings_changed_handler;
	cbs.unit_changed = prv_settings_changed_handler;
	cbs.log_period_changed = prv_settings_changed_handler;
	cbs.data_transfer_start = prv_data_trsnf_start_handler;
	cbs.data_transfer_stop = prv_data_trsnf_stop_handler;
	cbs.calibrate_auto_on_off = prv_auto_on_th_btn_handler;
	cbs.update_firmware = btldr_load;
	cbs.restore_defaults = prv_restore_defaults_btn_cb;
	cbs.refresh = prv_refresh_btn_cb;
	cbs.edit_gauge = prv_edit_gauges_cb;
	ui_settings_screen_create(parent, &cbs);

	/* Init the graph screen so it appears third on the parent. */
	ui_graph_init(parent);

	/* Init the gauges module for displaying gauges. */
    static ui_gauges_style_t default_style =
    {
        .bg_color =         UI_COLOR_BLACK,
        .indicator_color =  UI_COLOR_RED,
        .divider_color =    UI_COLOR_DARK_GRAY,
        .data_lbl_color = UI_COLOR_WHITE,
        .desc_lbl_color = UI_COLOR_WHITE,
        .tick_color = UI_COLOR_WHITE,
        .indicator = UI_GAUGES_INDICATOR_NEEDLE,
        .needle_start = 115,
        .needle_end = 200,
        .indicator_width = 8,
    };

    const char* const fallback_font_name = "Roboto";
    const uint8_t data_text_size = 36;
    const uint8_t desc_text_size = 24;
    const uint8_t tick_text_size = 22;
    res = filesys_read_from_file(&default_style, sizeof(ui_gauges_style_t), FILE_MNGR_GAUGE_STYLE_FILE_PATH);
    if (res == FR_OK)
    {
    	//The file exists and was opened.
    	/* Create the fonts needed if we have the info for them. */
    	const char* data_font_name = default_style.data_font_name;
    	uint8_t data_size = default_style.data_font_size;
    	default_style.data_font = cg_fonts_get_builtin_font(data_font_name, data_size);
    	if (default_style.data_font == NULL)
    	{
    		default_style.data_font = cg_fonts_get_builtin_font(fallback_font_name, data_text_size);
        	strcpy(default_style.data_font_name, fallback_font_name);
        	default_style.data_font_size = data_text_size;
    	}

    	const char* desc_font_name = default_style.desc_font_name;
    	uint8_t desc_size = default_style.desc_font_size;
    	default_style.desc_font = cg_fonts_get_builtin_font(desc_font_name, desc_size);
    	if (default_style.desc_font == NULL)
    	{
    		default_style.desc_font = cg_fonts_get_builtin_font(fallback_font_name, desc_text_size);
        	strcpy(default_style.desc_font_name, fallback_font_name);
        	default_style.desc_font_size = desc_text_size;

    	}

    	const char* tick_font_name = default_style.tick_font_name;
    	uint8_t tick_size = default_style.tick_font_size;
    	default_style.tick_font = cg_fonts_get_builtin_font(tick_font_name, tick_size);
    	if (default_style.tick_font == NULL)
    	{
    		default_style.tick_font = cg_fonts_get_builtin_font(fallback_font_name, tick_text_size);
    		strcpy(default_style.tick_font_name, fallback_font_name);
    		default_style.tick_font_size = tick_text_size;
    	}

    }
    else if (res == FR_NO_FILE || res == FR_NO_PATH)
    {
    	//The file hasnt been created.
    	/* Create the fonts needed if we have the info for them. */
    	default_style.data_font = cg_fonts_get_builtin_font(fallback_font_name, data_text_size);
    	strcpy(default_style.data_font_name, fallback_font_name);
    	default_style.data_font_size = data_text_size;

    	default_style.desc_font = cg_fonts_get_builtin_font(fallback_font_name, desc_text_size);
    	strcpy(default_style.desc_font_name, fallback_font_name);
    	default_style.desc_font_size = desc_text_size;


    	default_style.tick_font = cg_fonts_get_builtin_font(fallback_font_name, tick_text_size);
    	strcpy(default_style.tick_font_name, fallback_font_name);
    	default_style.tick_font_size = tick_text_size;


    	filesys_save_to_file(&default_style, sizeof(ui_gauges_style_t), FILE_MNGR_GAUGE_STYLE_FILE_PATH, prv_file_saved_cb);
    }
    else
    {
    	//Some other EEPROM error.
    }
    ui_gauges_init(&default_style);

    /* Start and notify file manager to run once to update the file list. */
   	file_mngr_run();
    file_mngr_notify();
	pwr_monitor_add_low_pwr_mode_cb((void(*))file_mngr_stop);

	/* Update the settings screen menu items with what is saved in EEPROM. */
	prv_get_settings_scr_values_from_eeprom();		//This populates the UI.
	prv_update_units();								//This brings the OBD II module up to date with whatever is in the UI.

	/* Read and set the on/off thresholds in power monitor. */
	prv_get_on_off_thresholds_from_eeprom();

    /* Set the low power mode callback. This will run before the device enters low power mode. */
    pwr_monitor_add_low_pwr_mode_cb(prv_low_power_mode_cb);

    /* Updates the brightness slider, units dropdown boxes, on/off thresholds, data logging period textbox, etc. */
    //prv_update_settings_from_eeprom();

    prv_update_units();
    
	/* Wait for the CAN controller to initialize. */
	if (!can_obd_is_init( pdMS_TO_TICKS(10000) ) )
	{
		error_show_msgbox("Error: UDS driver timeout.");
	}

    /* Wait for the timer to expire and notify the task then switch to the gauges screen. */
    ulTaskNotifyTakeIndexed(0, true, PRV_CG_OBD_INIT_TIMER_DURATION_MS);
    ui_parent_load();
    app_gauges_run();
    vTaskDelete(NULL);
}

static void prv_brightness_slider_handler(uint8_t pct)
{
	uint32_t timer_val = (605 * pct) + 5000;			//Map the slider value of 0 to 100 to 5000 to 65535.
	timer_set_pwm_duty_cycle(TIM12, timer_val, 1);
}

static void prv_settings_changed_handler()
{
	ui_settings_screen_values_t* settings = settings_scr_get_values();
	/* This will start a task to save the settings to NVM. */
	filesys_save_to_file(settings, sizeof(ui_settings_screen_values_t), FILE_MNGR_SETTINGS_FILE_PATH, prv_file_saved_cb);
}

static void prv_file_saved_cb(FRESULT res)
{
	if (res != FR_OK)
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("WARN: filesys_save_to_file failed to save file.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
	}
}

static void prv_cg_obd_init_timer_cb(TimerHandle_t timer)
{
	xTaskNotifyGiveIndexed(prv_cg_obd_init_task_handle, 0);
}


static void prv_get_settings_scr_values_from_eeprom()
{
	ui_settings_screen_values_t settings;
	FRESULT res = filesys_read_from_file(&settings, sizeof(ui_settings_screen_values_t), FILE_MNGR_SETTINGS_FILE_PATH);
	if (res == FR_OK)
	{
		ui_settings_screen_set_values(&settings);	//This updates the values on the UI.
	}
}

static void prv_data_trsnf_start_handler()
{
	pwr_monitor_suspend();
	usb_connect(USB_FS_EEPROM);
}

static void prv_data_trsnf_stop_handler()
{
	usb_disconnect();
	pwr_monitor_resume();
}

static void prv_auto_on_th_btn_handler(lv_event_t* e)
{
	/* Lets do it like we did in the off th btn handler. */
	/* Get the current input voltage. */
	float current_input_voltage = pwr_monitor_get_last_conversion_volts();

	/* Get the current LOW threshold and rewrite the limits to pwr monitor. */
	float low_th = current_input_voltage - 1;
	current_input_voltage -= 0.25;		//Make this a little lower.

	/*
	 * This sets the auto off threshold to the current voltage at the op-
	 * amp - 1V and the auto on threshold to the current voltage at the
	 * op-amp - 0.25V.
	 */
	pwr_monitor_set_auto_on_off_th(low_th, current_input_voltage);		//Set that shit in the pwr monitor.

	/* Make a message box to read out the levels. */
	const char* const msgbox_txt_prefix = "On/off thresholds set to:\n";
	char* msgbox_txt = (char*)malloc(strlen(msgbox_txt_prefix) + 28);
	float low = pwr_monitor_get_off_th_volts();
	float high = pwr_monitor_get_on_th_volts();
	snprintf(msgbox_txt, strlen(msgbox_txt_prefix) + 28, "%s%.4gV / %.4gV", msgbox_txt_prefix, high, low);
	lv_obj_t* msgbox = ui_helpers_show_msgbox(msgbox_txt, NULL, NULL);
	ui_helpers_add_msgbox_close_btn(msgbox, NULL);
	ui_style_msgbox(msgbox);
	free(msgbox_txt);
	prv_save_on_off_thresholds_to_eeprom();		//Save it to the EERPOM.
}

static void prv_save_on_off_thresholds_to_eeprom()
{
	static float thresholds[2];
	thresholds[0] = pwr_monitor_get_off_th_volts();
	thresholds[1] = pwr_monitor_get_on_th_volts();
	filesys_save_to_file(thresholds, sizeof(float) * 2, FILE_MNGR_PWR_MONITOR_CFG_PATH, prv_file_saved_cb);
}

static void prv_get_on_off_thresholds_from_eeprom()
{
	float thresholds[2];
	FRESULT res = filesys_read_from_file(thresholds, sizeof(thresholds) * 2, FILE_MNGR_PWR_MONITOR_CFG_PATH);
	if (res == FR_OK)
	{
		pwr_monitor_set_auto_on_off_th(thresholds[0], thresholds[1]);
	}
	else if (res != FR_NO_FILE)
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("WARN: Failed to load pwr monitor thresholds from NVM.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
	}
}

static void prv_refresh_btn_cb(lv_event_t* e)
{
	/* Stop the CAN and gauge tasks and restart them. */
	/* Wait until all the tasks have been stopped. */
	rcc_sw_reset();
}

static void prv_restore_defaults_btn_cb(lv_event_t* e)
{
	FRESULT res1;
	FRESULT res2;
	FRESULT res3;
	res1 = sys_mem_create_eeprom_fs();
	if (res1 != FR_OK)
	{
		error_show_msgbox_from_lvgl_task("Failed to create file system.");
	}
	res1 = file_mngr_create_default_config_file();
	if (res1 != FR_OK)
	{
		lv_obj_t* msg_box = ui_helpers_show_msgbox("Failed to restore config file.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msg_box, NULL);
	}
	res2 = file_mngr_create_default_vin_file();
	if (res2 != FR_OK)
	{
		lv_obj_t* msg_box = ui_helpers_show_msgbox("Failed to restore VIN file.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msg_box, NULL);
	}
	res3 = f_mkdir("0:/Data Logs/");
	if (res3 != FR_OK)
	{
		error_show_msgbox("Failed to create logs directory.");
	}
	if (res1 == FR_OK && res2 == FR_OK && res3 == FR_OK)
	{
		lv_obj_t* msg_box = ui_helpers_show_msgbox("Default files restored.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msg_box, NULL);
	}
}

static void prv_low_power_mode_cb()
{
	can_transmit_delete_task(FDCAN1);
	file_mngr_stop();
	system_blink_stop();
	lv_port_stop(1000);
}

static void prv_update_units()
{
	ui_settings_screen_values_t* settings = settings_scr_get_values();
	switch (settings->pressure_unit)
	{
		case SETTINGS_PRESSURE_PSI:
			can_obd_change_pressure_units("PSI");
			break;
		case SETTINGS_PRESSURE_BAR:
			can_obd_change_pressure_units("bar");
			break;
	}

	switch (settings->temp_unit)
	{
		case SETTINGS_TEMP_F:
			can_obd_change_temperature_units("F");
			break;
	}

	switch (settings->speed_unit)
	{
		case SETTINGS_SPEED_MPH:
			can_obd_change_speed_units("mph");
			break;
	}

	switch (settings->torque_unit)
	{
		case SETTINGS_TORQUE_LBFT:
			can_obd_change_torque_units("ft-lbs");
			break;
	}

}

static void prv_edit_gauges_cb()
{
	static ui_gauge_style_editor_cb_t editor_cbs =
	{
		.back = prv_gauge_editor_back_cb,

	};
	ui_gauges_style_t* style = ui_gauges_get_style();
	lv_screen_load(ui_gauge_style_editor_create(style, &editor_cbs));
}

static void prv_gauge_editor_back_cb()
{
	ui_parent_load();
	ui_gauges_style_t* style = ui_gauges_get_style();
	filesys_save_to_file(style, sizeof(ui_gauges_style_t), FILE_MNGR_GAUGE_STYLE_FILE_PATH, prv_file_saved_cb);
}

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
void cg_obd_initialize()
{
	/* Init and load the loading screen UI. */
	ui_loading_scr_init();
    ui_loading_scr_set_text(PRV_LOADING_SCREEN_TEXT VERSION);
    ui_loading_scr_load();

	/* Start the loading task. */
    xTaskCreate(prv_cg_obd_init_task, "CG_OBD_INIT", 2000 / 4, NULL, 1, &prv_cg_obd_init_task_handle);
}
