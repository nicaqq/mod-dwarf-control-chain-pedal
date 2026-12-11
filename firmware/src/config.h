#ifndef CONFIG_H
#define CONFIG_H

// Minimal configuration for Arduino Nano / ATmega328P
#define CC_FIRMWARE_MAJOR       0
#define CC_FIRMWARE_MINOR       1
#define CC_FIRMWARE_MICRO       0

#define CC_MAX_DEVICES          1
#define CC_MAX_ACTUATORS        6
#define CC_MAX_ACTUATORGROUPS   1
#define CC_MAX_ASSIGNMENTS      1
#define CC_MAX_OPTIONS_ITEMS    0
// Protocol frame capacity field is serialized even when option lists are disabled.
#define CC_OPTIONS_LIST_FRAME_SIZE 5
#define CC_UPDATES_FIFO_SIZE    8
#define MAX_PAGES               1
#define CC_STRING_NOT_SUPPORTED

#endif
