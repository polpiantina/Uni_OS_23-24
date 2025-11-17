#ifndef SO_NUCLEAR_COMMON
#define SO_NUCLEAR_COMMON

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/shm.h>

/* --- GENERIC USEFUL MACROS --- */
#define MAX(a,b) a > (b) ? (a) : (b)
#define MIN(a,b) a < (b) ? (a) : (b)
#define WRITE(str) write(1, str, sizeof(str))
#define MAX_SNPRINTF_LEN 10
/* --- */

/* --- SHM SEMAPHORES INDEXES --- */
#define SHM_SEMAPHORES_QUANTITY 10
#define SHM_ATOMS_QUANTITY 0
#define SHM_ACTIVATION_QUANTITY 1
#define SHM_SPLITTING_QUANTITY 2
#define SHM_ENERGY_PRODUCED 3
#define SHM_NUCLEAR_WASTE_QUANTITY 4
#define SHM_ENERGY_ABSORBED 5
#define SHM_INHIBITOR_STATUS 6
#define SHM_INHIBITOR_SYNC 7
#define SHM_ENERGY_AVAILABLE 8
#define SHM_ATOMS_INHIBITED 9
/* --- */

/* --- NUMBER OF ARGUMENTS PER PROCESS --- */
#define FORK_ACTIVATOR_ARGUMENTS 5
#define FORK_ATOM_ARGUMENTS 9
#define FORK_DUMMY_ARGUMENTS 3
#define FORK_INHIBITOR_ARGUMENTS 5
#define FORK_SUPPLY_ARGUMENTS 6
/* --- */

/* --- COMMON ARGUMENTS INDEXES --- */
#define FORK_COMMON_FILENAME 0
#define FORK_COMMON_STARTUP_SEM_INDEX 1
#define FORK_COMMON_STATS_SHM_INDEX 2
#define FORK_COMMON_STATS_SEM_INDEX 3
#define FORK_COMMON_ATOMS_LIMIT 4
/* --- */

/* --- ADDITIONAL ARGUMENTS INDEXES --- */
#define FORK_ATOM_PROCESS_GROUP 5
#define FORK_ATOM_MIN_ATOMIC_NUMBER 6
#define FORK_ATOM_MAX_ATOMIC_NUMBER 7
/* --- */

typedef struct stats_struct reactor_stats;

struct stats_struct {
	int atoms_quantity_current;
	int atoms_quantity_total;
	int activation_quantity_current;
	int activation_quantity_total;
	int splitting_quantity_current;
	int splitting_quantity_total;
	int energy_produced_current;
	int energy_produced_total;
	int nuclear_waste_quantity_current;
	int nuclear_waste_quantity_total;
	int energy_absorbed_current;
	int energy_absorbed_total;
	int atoms_inhibited_current;
	int atoms_inhibited_total;
	int inhibitor_status;
	int energy_available;
};

long int set_custom_timer(timer_t timer_id, unsigned int nanoseconds_init, unsigned int nanoseconds_interval);
void print_config(void);
int fork_process(char** arguments, char** envp, pid_t master);
void generate_atoms(int quantity, char** atom_arguments, pid_t master);
void sem_set(int sem_id, int index, int value);
void sem_lock(int sem_id, short unsigned int index);
void sem_release(int sem_id, short unsigned int index);
void sem_wait(int sem_id, short unsigned int index);

#endif //SO_NUCLEAR_COMMON
