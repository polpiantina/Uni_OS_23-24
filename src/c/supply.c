#include "../headers/common.h"
#include "../headers/supply.h"

pid_t this;
pid_t this_group;
pid_t master;
int startup_sem_id;
int stats_shm_id;
int stats_sem_id;
char startup_sem_id_str[MAX_SNPRINTF_LEN];
reactor_stats * stats_shm;
sigset_t critical_section_mask;
timer_t timer_id;
int config_atoms_new;
char atom_group_str[MAX_SNPRINTF_LEN];
char atomic_number_min_str[MAX_SNPRINTF_LEN];
char atomic_number_max_str[MAX_SNPRINTF_LEN];
int config_step;
long int time_left;
int spawn;
int atoms_limit;

void spawn_era(char** args) {
	int atoms_to_generate;

	sigprocmask(SIG_BLOCK, &critical_section_mask, NULL);
	sem_lock(stats_sem_id, SHM_INHIBITOR_STATUS);
	int inhibitor_status = stats_shm->inhibitor_status;
	sem_release(stats_sem_id, SHM_INHIBITOR_STATUS);
	sigprocmask(SIG_UNBLOCK, &critical_section_mask, NULL);
	if(inhibitor_status) {
		sigprocmask(SIG_BLOCK, &critical_section_mask, NULL);
		sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
		int current_atoms = stats_shm->atoms_quantity_current;
		sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);
		sigprocmask(SIG_UNBLOCK, &critical_section_mask, NULL);
		int diff = atoms_limit - current_atoms;
		atoms_to_generate = MIN(diff, config_atoms_new);
	} else {
		atoms_to_generate = config_atoms_new;
	}
	generate_atoms(atoms_to_generate, args, master);
	// introduced occasional fix to help deal with edge cases, it's not perfect

	sigprocmask(SIG_BLOCK, &critical_section_mask, NULL);
	sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
	stats_shm->atoms_quantity_current += atoms_to_generate;	// was config_atoms_new by mistake
	stats_shm->atoms_quantity_total += atoms_to_generate;	// use config_atoms_new by mistake
	sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);
	sigprocmask(SIG_UNBLOCK, &critical_section_mask, NULL);
}

void handle_signal(int signum) {
	switch(signum) {
		case SIGINT:
			if(time_left == -1) {
				kill(master, SIGINT);
				time_left = set_custom_timer(timer_id, 0, 0);
			}
			break;
		case SIGUSR1:
			set_custom_timer(timer_id, (unsigned int) time_left, (unsigned int) config_step);
			time_left = -1;
			break;
		case SIGALRM:
			spawn++;
			break;
		case SIGTERM:
//		case SIGKILL:
		case SIGQUIT:
			kill(master, SIGUSR2);
			timer_delete(timer_id);
			shmdt(stats_shm);
			exit(EXIT_SUCCESS);
		default:
			break;
	}
}

int main(int argc, char** argv){
	this = getpid();
	this_group = getpgrp();
	master = getppid();

	if(argc != FORK_SUPPLY_ARGUMENTS-1) {
		fprintf(stderr, "ERROR: wrong number of supply arguments\n");
		kill(master, SIGUSR2);
		exit(EXIT_FAILURE);
	}

	startup_sem_id = atoi(argv[FORK_COMMON_STARTUP_SEM_INDEX]);
	stats_shm_id = atoi(argv[FORK_COMMON_STATS_SHM_INDEX]);
	stats_sem_id = atoi(argv[FORK_COMMON_STATS_SEM_INDEX]);

	stats_shm = shmat(stats_shm_id, NULL, 0);

	snprintf(startup_sem_id_str, MAX_SNPRINTF_LEN, "-1");

	atoms_limit = atoi(argv[FORK_COMMON_ATOMS_LIMIT]);

	config_atoms_new = atoi(getenv("N_ATOMI_NEW"));
	config_step = atoi(getenv("STEP_ALIMENTAZIONE"));
	time_left = config_step;
	int config_atomic_n_min = atoi(getenv("MIN_N_ATOMICO"));
	int config_atomic_n_max = atoi(getenv("MAX_N_ATOMICO"));

	snprintf(atom_group_str, MAX_SNPRINTF_LEN, "%d", master);
	snprintf(atomic_number_min_str, MAX_SNPRINTF_LEN, "%d", config_atomic_n_min);
	snprintf(atomic_number_max_str, MAX_SNPRINTF_LEN, "%d", config_atomic_n_max);

/* --- START ATOM INITIALIZATION --- */
	char * atom_arguments[FORK_ATOM_ARGUMENTS];

	atom_arguments[FORK_COMMON_FILENAME] = "bin/atom";
	atom_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	atom_arguments[FORK_COMMON_STATS_SHM_INDEX] = argv[FORK_COMMON_STATS_SHM_INDEX];
	atom_arguments[FORK_COMMON_STATS_SEM_INDEX] = argv[FORK_COMMON_STATS_SEM_INDEX];
	atom_arguments[FORK_COMMON_ATOMS_LIMIT] = argv[FORK_COMMON_ATOMS_LIMIT];
	atom_arguments[FORK_ATOM_PROCESS_GROUP] = atom_group_str;
	atom_arguments[FORK_ATOM_MIN_ATOMIC_NUMBER] = atomic_number_min_str;
	atom_arguments[FORK_ATOM_MAX_ATOMIC_NUMBER] = atomic_number_max_str;
	atom_arguments[FORK_ATOM_ARGUMENTS-1] = NULL;
/* --- END ATOM INITIALIZATION --- */

/* --- START SIGNAL MASKS --- */
	sigemptyset(&critical_section_mask);
	sigaddset(&critical_section_mask, SIGINT);
	sigaddset(&critical_section_mask, SIGUSR1);
	sigaddset(&critical_section_mask, SIGALRM);
	sigaddset(&critical_section_mask, SIGTERM);
/* --- END SIGNAL MASKS --- */

/* --- START SIGNAL HANDLERS --- */
	struct sigaction sa = {
			.sa_handler = handle_signal,
			.sa_mask = critical_section_mask,
			.sa_flags = SA_RESTART
	};
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGALRM, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
//	sigaction(SIGKILL, &sa, NULL);	// doesn't get handled
	sigaction(SIGQUIT, &sa, NULL);

	struct sigaction child_sa = {
			.sa_handler = SIG_DFL,
			.sa_flags = SA_NOCLDWAIT
	};
	sigaction(SIGCHLD, &child_sa, NULL);
/* --- END SIGNAL HANDLERS --- */

	timer_create(CLOCK_REALTIME, NULL, &timer_id);

	spawn = 0;

//	update semaphore to signal that setup is done
	sem_lock(startup_sem_id, 0);

	while(1) {
		pause();
		while(spawn) {
			spawn_era(atom_arguments);
			spawn--;
		}
	}

	return 0;
}
