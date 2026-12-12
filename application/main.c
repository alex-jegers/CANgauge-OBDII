/**
 * @file main.c
 * @brief Program entry point.
 */
#include "applications.h"
#include "cangauge.h"

int main(void)
{
	/* Configures the clocks to run at full speed in full power mode. */
  	rcc_main_clock_config();

	/* Initializes the external SDRAM. */
	fmc_init_sdram();

	/* Enable the hardware floating point unit (ensure this is enabled in project settings too). */
	system_init_fpu();

	system_init();

	/* Creates a task to finish the rest of the system initialization. */
   	xTaskCreate(system_task_init, "SYS_INIT", 650, NULL, 5, NULL);

   	/* Enable the battery monitor. */
   	pwr_monitor_run(3);

   	/* Start the file manager task. */
   	file_mngr_run();

	/* Load the menu screen. */
	system_set_application_init_cb(cg_obd_initialize);

	/* Starts the FreeRTOS scheduler. */
	vTaskStartScheduler();

	/* Should never reach here. */
   	while(1);
}


