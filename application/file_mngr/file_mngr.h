
#ifndef _FILE_MNGR_H_
#define _FILE_MNGR_H_

#ifdef __cplusplus
extern "C" {
#endif

/**********     INCLUDES        **********/
#include "cangauge.h"

/**********     TYPEDEFS         **********/

/**********     DEFINES      **********/
/* Directory for device settings. */
#define FILE_MNGR_DEVICE_SETTINGS_DIR		"0:/dev/"

/* Path for settings that are displayed on the settings screen.*/
#define FILE_MNGR_SETTINGS_FILE_PATH		FILE_MNGR_DEVICE_SETTINGS_DIR"settings_scr"

/* Path for the gauge style struct. */
#define FILE_MNGR_GAUGE_STYLE_FILE_PATH		FILE_MNGR_DEVICE_SETTINGS_DIR"gauge_style"

/*
 * Path for the pwr monitor on and off thresholds. Holds an array of two floats,
 * the first being the low threshold and second being the high threshold.
 */
#define FILE_MNGR_PWR_MONITOR_CFG_PATH		FILE_MNGR_DEVICE_SETTINGS_DIR"pwr_monitor"
#define FILE_MNGR_CONFIG_FILE_PATH			"0:/System Data.txt" //Deprecated.
#define FILE_MNGR_LONGEST_CONFIG_STR_LEN	35						//Deprecated. The longest string in the config file + some margin, useful for allocating memory before reading a string from the config file.

/**********     GLOBAL VARIABLE DECLRATIONS     **********/

/**********		GLOBAL FUNCTION DECLRATIONS		**********/
/**
 * name:
 *      desc:
 *      params:
 *      returns:
 */
bool file_mngr_run();
bool file_mngr_stop();
void file_mngr_notify();

/**
 * @brief gets a line of data from the config file.
 * @param data_to_get A pointer to a string of the header of the data wanted (i.e. "LAST GAUGES STATE").
 * @param data_buf A buffer where the line will be written to.
 * @returns The number of bytes written to data_buf.
 */
uint32_t file_mngr_get_config_data(const char* data_to_get, char* data_buf);

/**
 * sys_mem_set_config_data:
 * 		desc: overwrites new data to the config file.
 * 		params:
 * 			data: the line of data to write (i.e. "LAST GAUGES STATE,0,0,0,0).
 */
void file_mngr_set_config_data(char* data);

FRESULT file_mngr_create_default_config_file();
FRESULT file_mngr_create_default_vin_file();

/**
 * @brief Saves the VIN to a file.
 * @todo This currently depends on can_uds.h. Idk if ideal, it's the only function in this file that
 * uses can_uds.h maybe there is a better way to get the availabe CAN data without including can_uds.h. 
 * @param vin The VIN string to be saved. Must be 17 characters long.
 * @return FR_OK if successful, otherwise an error code.
 */
FRESULT file_mngr_save_vin_to_file(char* vin);
FRESULT file_mngr_config_file_exists();

/**
 * sys_mem_csv_split
 * 		desc: returns an element (index) from a string of comma separated values.
 */
char* file_mngr_csv_split(char* str, uint32_t index);

/**
 * sys_mem_csv_get_num_cols	TODO:find a better file to put this.
 * 		desc:
 */
uint32_t file_mngr_csv_get_num_cols(char* str);



#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif  //_TEMPLATE_H_
