#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <sys/resource.h>

/* --- CONFIG --- */
#define CONFIG_SIZE 9
#define DAY_NSEC 1000000000
#define TERM_TIMEOUT 0
#define TERM_EXPLODE 1
#define TERM_BLACKOUT 2
#define TERM_MELTDOWN 3
#define TERM_ERROR 4
#define TERM_KEYBOARD_INTERRUPT 5
/* --- */

/* --- STRINGS --- */
#define LASTCOMPILE printf("%s last compiled: %s - %s\n", __FILE__, __DATE__, __TIME__);
/* --- */
