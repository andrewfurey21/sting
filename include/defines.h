#ifndef DEFINES_H
#define DEFINES_H

#define true  1
#define false 0

#define KB * 1024
#define MB KB KB
#define GB MB KB

#define MAX_FILE_NUM_BYTES 2 KB
#define END_OF_FILE_CHAR -1
#define COLUMN_LIMIT 255
#define LINE_LIMIT 255


#define BLACK(x)           "\033[30m" x "\033[0m"
#define RED(x)             "\033[31m" x "\033[0m"
#define GREEN(x)           "\033[32m" x "\033[0m"
#define YELLOW(x)          "\033[33m" x "\033[0m"
#define BLUE(x)            "\033[34m" x "\033[0m"
#define MAGENTA(x)         "\033[35m" x "\033[0m"
#define CYAN(x)            "\033[36m" x "\033[0m"
#define WHITE(x)           "\033[37m" x "\033[0m"

#define BRIGHT_BLACK(x)    "\033[90m" x "\033[0m"
#define BRIGHT_RED(x)      "\033[91m" x "\033[0m"
#define BRIGHT_GREEN(x)    "\033[92m" x "\033[0m"
#define BRIGHT_YELLOW(x)   "\033[93m" x "\033[0m"
#define BRIGHT_BLUE(x)     "\033[94m" x "\033[0m"
#define BRIGHT_MAGENTA(x)  "\033[95m" x "\033[0m"
#define BRIGHT_CYAN(x)     "\033[96m" x "\033[0m"
#define BRIGHT_WHITE(x)    "\033[97m" x "\033[0m"

#define STATIC_ARRAY_LENGTH(arr) ((sizeof(arr) / sizeof(arr[0])))

#endif
