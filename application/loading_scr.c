/**********     INCLUDES        **********/
#include "loading_scr.h"

#include "applications.h"
#include "ui/ui_gauges.h"
#include "ui/ui_settings_screen.h"
#include "ui/ui_graph.h"
#include "ui/ui_loading_scr.h"
#include "ui/ui_parent.h"
#include "ui/ui_styles.h"
#include "cangauge.h"   //All the kernel files.

#include "version.h"
#include <stdio.h>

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

static void prv_brightness_slider_handler(uint8_t pct);	//Handler for the brightness slider being changed.
static void prv_settings_changed_handler();					//Handler for the following: Brightness slider released, any uints dropdown changed, the keypad being closed after editing the data log rate TA.
static void prv_update_settings_from_eeprom();				//Updates the brightness slider position and unit drop down boxes with the values saved in eeprom.
static void prv_settings_saved_cb(FRESULT res);				//Callback from filesys for when the file save for the settings completes.
static void prv_data_trsnf_btn_handler(lv_event_t* e);
static void prv_auto_on_th_btn_handler(lv_event_t* e);		//Handler for the auto on threshold button.
static void prv_save_on_off_thresholds_to_eeprom();			//What the function says.
static void prv_restore_defaults_btn_cb(lv_event_t* e);	    //Handler for the restore defaults button being pressed. Write the default VIN file and system info.

static void prv_refresh_btn_cb(lv_event_t* e);			    //Handler for the refresh button being pressed. Just triggers a SW reset.
static void prv_low_power_mode_cb();                        //Call back for when the device is entering low power mode.
static void prv_update_units();							    //Updates the units for the gauges based on what's in the config file.

static void prv_cg_obd_init_timer_cb(TimerHandle_t timer);  //Just a 3ish second timer to make sure the loading screen has been displayed for long enough.

/**********		STATIC FUNCTION DEFINITIONS		**********/
static void prv_cg_obd_init_task(void* args)
{
	//Starts a timer so the loading screen stays on for a time of PRV_CG_OBD_INIT_TIMER_DURATION_MS even if the init function finishes first.
	prv_cg_obd_init_timer = xTimerCreate("CG_OBD_INIT", pdMS_TO_TICKS(PRV_CG_OBD_INIT_TIMER_DURATION_MS), pdFALSE, NULL, prv_cg_obd_init_timer_cb);

	/* Start the CAN receiver task. */
	assert( can_obd_run() == pdPASS );

	if (prv_cg_obd_init_timer != NULL)
	{
		xTimerStart(prv_cg_obd_init_timer, 0);
	}

    /* Try to initialize the EEPROM file system,
        if it doesnt exist try to create it.
     */
    if (sys_mem_init_eeprom_fs() != FR_OK)
	{
		if (sys_mem_create_eeprom_fs() != FR_OK)
		{
			//EEPROM error.
		}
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

    /* Notify file manager to run once to update the file list. */
	file_mngr_notify();
	pwr_monitor_add_low_pwr_mode_cb((void(*))file_mngr_stop);

    /* Set all the miscellaneous UI interaction callbacks. */
    assert(lv_port_take_lvgl_mutex(portMAX_DELAY));
    //ui_set_brightness_slider_event_cb(prv_brightness_slider_handler);			//The brightness slider is changed (change the screen brightness).
    //ui_set_settings_scr_load_event_cb(prv_update_settings_from_eeprom);			//The settings screen is loaded (recall the screen brightness value and demo mode status).
    //ui_set_save_settings_cb(prv_save_settings_lvgl_cb);							//Start the gauges and CAN tasks again.
    //ui_set_settings_data_trnsf_btn_event_cb(prv_data_trsnf_btn_handler);		//Connect the EEPROM file system to USB.
    ui_add_refresh_btn_event_cb(prv_refresh_btn_cb);							//The refresh button is pressed (restart the CAN connection.
    //ui_settings_set_restore_defaults_btn_event_cb(prv_restore_defaults_btn_cb);	//Restore defaults button pressed.
    //ui_add_settings_firmware_update_btn_event_cb(btldr_load);					//Update firmware button callback.
    //ui_settings_set_numberpad_closed_cb(prv_numberpad_closed_cb);
    //ui_settings_set_auto_on_th_btn_cb(prv_auto_on_th_btn_handler);
    lv_port_give_lvgl_mutex();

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

	/* Before calling to save the file make sure the directory exists. */
	FILINFO fno;
	FRESULT res = f_stat(FILE_MNGR_DEVICE_SETTINGS_DIR, &fno);
	if (res == FR_NO_PATH || res == FR_NO_FILE)
	{
		res = f_mkdir(FILE_MNGR_DEVICE_SETTINGS_DIR);
	}
	if (res != FR_OK)
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("ERROR: File sys error in prv_settings_changed_handler.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
		return;
	}
	filesys_save_to_file(settings, sizeof(ui_settings_screen_values_t), "0:/dev/ui_settings.bin", prv_settings_saved_cb);
}

static void prv_settings_saved_cb(FRESULT res)
{
	if (res != FR_OK)
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("WARN: Failed to save settings.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
	}
	else
	{
		lv_obj_t* msgbox = ui_helpers_show_msgbox("PASS: Settings saved.", NULL, NULL);
		ui_helpers_add_msgbox_close_btn(msgbox, NULL);
		ui_style_msgbox(msgbox);
	}
}

static void prv_cg_obd_init_timer_cb(TimerHandle_t timer)
{
	xTaskNotifyGiveIndexed(prv_cg_obd_init_task_handle, 0);
}


static void prv_update_settings_from_eeprom()
{
	ui_settings_screen_values_t* settings = NULL;
	FRESULT res = filesys_read_from_file(settings, sizeof(ui_settings_screen_values_t), "0:/dev/ui_settings.bin");
	if (res == FR_OK)
	{
		ui_settings_screen_set_values(settings);
	}
}

static void prv_data_trsnf_btn_handler(lv_event_t* e)
{

	static lv_obj_t* msg_box = NULL;
	if (msg_box != NULL)	//It's closing the message box.
	{
		lv_obj_t* btn = lv_event_get_target(e);
		lv_obj_t* footer = lv_obj_get_parent(btn);
		lv_obj_t* msgbox = lv_obj_get_parent(footer);
		lv_obj_delete(msgbox);
		usb_disconnect();
		msg_box = NULL;
		pwr_monitor_resume();
	}
	else	//It was the data transfer button.
	{
		lv_obj_t* btn = lv_event_get_target_obj(e);
		lv_obj_t* lbl = lv_obj_get_child(btn, 0);
		pwr_monitor_suspend();
		msg_box = ui_helpers_show_msgbox("Entering mass storage mode.", "Close", prv_data_trsnf_btn_handler);
		usb_connect(USB_FS_EEPROM);
	}

}

static void prv_auto_on_th_btn_handler(lv_event_t* e)
{
	/* Lets do it like we did in the off th btn handler. */
	/* Get the current input voltage. */
	float current_input_voltage = pwr_monitor_get_last_conversion_volts();

	/* Get the current LOW threshold and rewrite the limits to pwr monitor. */
	float low_th = current_input_voltage - 1;
	current_input_voltage -= 0.25;		//Make this a little lower.
	pwr_monitor_set_auto_on_off_th(low_th, current_input_voltage);		//Set that shit in the pwr monitor.

	const char* const msgbox_txt_prefix = "On/off thresholds set to: ";
	char* msgbox_txt = (char*)malloc(strlen(msgbox_txt_prefix) + 28);
	float low = pwr_monitor_get_off_th_volts();
	float high = pwr_monitor_get_on_th_volts();
	snprintf(msgbox_txt, strlen(msgbox_txt_prefix) + 28, "%s%.4gV / %.4gV", msgbox_txt_prefix, high, low);
	lv_obj_t* msgbox = ui_helpers_show_msgbox(msgbox_txt, NULL, NULL);
	ui_helpers_add_msgbox_close_btn(msgbox, NULL);
	free(msgbox_txt);
	prv_save_on_off_thresholds_to_eeprom();		//Save it to the EERPOM.
}

static void prv_save_on_off_thresholds_to_eeprom()
{
	char* str_buf = (char*)malloc(FILE_MNGR_LONGEST_CONFIG_STR_LEN);	//Allocate some memory for the strings.
	if (str_buf == NULL) { return; }									//Quick null check.

	float low_th = pwr_monitor_get_off_th_volts();		//Get the off/low threshold.
	snprintf(str_buf, FILE_MNGR_LONGEST_CONFIG_STR_LEN, "OFF THRESHOLD VOLTS,%.2f,\n", low_th);	//Write that shit to a string to save to the config file.
	file_mngr_set_config_data(str_buf);		//Save that shit to the config file.

	/* Rinse and repeat with the high/on threshold. */
	float high_th = pwr_monitor_get_on_th_volts();		//Get the current threshold from pwr_monitor.
	snprintf(str_buf, FILE_MNGR_LONGEST_CONFIG_STR_LEN, "ON THRESHOLD VOLTS,%.2f,\n", high_th);		//Format that shit into a string.
	file_mngr_set_config_data(str_buf);		//Write that string to the config file.

	free(str_buf);	//Last but not least lets free that string memory.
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
	char buf[25];
	char* split;
	char pressure_units[4];
	char temperature_units[2];
	char speed_units[4];
	char torque_units[8];

	file_mngr_get_config_data("PRESSURE UNITS", buf);
	split = file_mngr_csv_split(buf, 1);
	strcpy(pressure_units, split);

	file_mngr_get_config_data("TEMPERATURE UNITS", buf);
	split = file_mngr_csv_split(buf, 1);
	strcpy(temperature_units, split);

	file_mngr_get_config_data("SPEED UNITS", buf);
	split = file_mngr_csv_split(buf, 1);
	strcpy(speed_units, split);

	file_mngr_get_config_data("TORQUE UNITS", buf);
	split = file_mngr_csv_split(buf, 1);
	strcpy(torque_units, split);

	/* If the units are something other than the default, update them in the CAN UDS array. */
	if (strcmp(pressure_units, "kPa"))
	{
		can_obd_change_pressure_units(pressure_units);
	}
	if (strcmp(temperature_units, "C"))
	{
		can_obd_change_temperature_units(temperature_units);
	}
	if (strcmp(speed_units, "kph"))
	{
		can_obd_change_speed_units(speed_units);
	}
	if (strcmp(torque_units, "Nm"))
	{
		can_obd_change_torque_units(torque_units);
	}

}

/**********		GLOBAL FUNCTION DEFINITIONS		**********/
void cg_obd_initialize()
{
	/* Load the UI. */
	/* Get the parent object to pass to the sub-module UIs. */
	lv_obj_t* parent = ui_parent_init();

	/* Call this first so it appears in the first slot of the parent screen. */
	ui_gauges_init(parent);

	/* Assign the function callbacks for the settings screen and start that up next. */
	static ui_settings_screen_cb_t cbs;
	cbs.brightness_changed = prv_brightness_slider_handler;
	cbs.brightness_slider_released = prv_settings_changed_handler;
	cbs.unit_changed = prv_settings_changed_handler;
	cbs.log_period_changed = prv_settings_changed_handler;
	ui_settings_screen_create(parent, &cbs);

	/* Init the graph screen so it appears third on the parent. */
	ui_graph_init(parent);

	/* Init and load the loading screen UI. */
	ui_loading_scr_init();
    ui_loading_scr_set_text(PRV_LOADING_SCREEN_TEXT VERSION);
    ui_loading_scr_load();

	/* Start the loading task. */
    xTaskCreate(prv_cg_obd_init_task, "CG_OBD_INIT", 2000 / 4, NULL, 1, &prv_cg_obd_init_task_handle);
}
