#ifndef CONFIG_H
#define CONFIG_H

// Minimal configuration for Arduino Nano / ATmega328P
#define CC_FIRMWARE_MAJOR       0
#define CC_FIRMWARE_MINOR       2
#define CC_FIRMWARE_MICRO       0

#define CC_MAX_DEVICES          1
#define CC_MAX_ACTUATORS        6
#define CC_MAX_ACTUATORGROUPS   1
#define CC_MAX_ASSIGNMENTS      1
#define CC_MAX_OPTIONS_ITEMS    20
// Four switch actuators x five option entries each (shared static option pool).
// Save SRAM: assignment captions/units are parsed but not retained; option labels
// are retained up to OPTION_LABEL_TEXT_SIZE bytes (wire protocol still consumes
// the full label).
#define CC_ASSIGNMENT_STRINGS_NOT_STORED
#define CC_OPTIONS_LIST_FRAME_SIZE 5
// Host updates are consumed every loop(); a deeper FIFO only costs SRAM.
#define CC_UPDATES_FIFO_SIZE    4
#define MAX_PAGES               1
// Do not define CC_STRING_NOT_SUPPORTED: Options requires list labels and indices.

#endif
