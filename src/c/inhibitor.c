#include "../headers/common.h"
#include "../headers/inhibitor.h"

pid_t this;
pid_t this_group;
pid_t master;
int stats_shm_id;
int stats_sem_id;
int startup_sem_id;
reactor_stats * stats_shm;
sigset_t critical_section_mask;
int inhibitor_status;
int energy_available;
int config_energy_explode_threshold;

void handle_signal(int signum) {
	switch(signum) {
		case SIGUSR1:
			sem_lock(stats_sem_id, SHM_INHIBITOR_STATUS);
			inhibitor_status = stats_shm->inhibitor_status;
			sem_release(stats_sem_id, SHM_INHIBITOR_STATUS);
			if(inhibitor_status) {
				sem_lock(stats_sem_id, SHM_ENERGY_AVAILABLE);
				energy_available = stats_shm->energy_available;
				sem_release(stats_sem_id, SHM_ENERGY_AVAILABLE);
				sem_lock(stats_sem_id, SHM_ENERGY_ABSORBED);
				// adaptive energy absorption - based on current levels of extra energy and explode threshold
				stats_shm->energy_absorbed_current = MIN(((int)((1.0 / ((double)config_energy_explode_threshold / (double)energy_available)) * energy_available)), energy_available);
				stats_shm->energy_absorbed_total += stats_shm->energy_absorbed_current;
				sem_release(stats_sem_id, SHM_ENERGY_ABSORBED);
			}
			//	let master know he can check absorbed energy
			sem_lock(stats_sem_id, SHM_INHIBITOR_SYNC);
			break;
		case SIGUSR2:
			sem_lock(stats_sem_id, SHM_INHIBITOR_STATUS);
			stats_shm->inhibitor_status = (stats_shm->inhibitor_status * -1) + 1;
			sem_release(stats_sem_id, SHM_INHIBITOR_STATUS);
			break;
		case SIGTERM:
//		case SIGKILL:
		case SIGQUIT:
			kill(master, SIGUSR2);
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

	if(argc != FORK_INHIBITOR_ARGUMENTS-1) {
		fprintf(stderr, "ERROR: wrong number of inhibitor arguments\n");
		kill(master, SIGUSR2);
		exit(EXIT_FAILURE);
	}

	startup_sem_id = atoi(argv[FORK_COMMON_STARTUP_SEM_INDEX]);
	stats_shm_id = atoi(argv[FORK_COMMON_STATS_SHM_INDEX]);
	stats_sem_id = atoi(argv[FORK_COMMON_STATS_SEM_INDEX]);

	stats_shm = shmat(stats_shm_id, NULL, 0);

	config_energy_explode_threshold = atoi(getenv("ENERGY_EXPLODE_THRESHOLD"));

/* --- START SIGNAL MASKS --- */
	sigemptyset(&critical_section_mask);
	sigaddset(&critical_section_mask, SIGUSR1);
	sigaddset(&critical_section_mask, SIGUSR2);
	sigaddset(&critical_section_mask, SIGTERM);
	sigaddset(&critical_section_mask, SIGINT);
/* --- END SIGNAL MASKS --- */

/* --- START SIGNAL HANDLERS --- */
	struct sigaction sa = {
			.sa_handler = handle_signal,
			.sa_mask = critical_section_mask,
			.sa_flags = SA_RESTART
	};
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGUSR2, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
//	sigaction(SIGKILL, &sa, NULL);	// doesn't get handled
	sigaction(SIGQUIT, &sa, NULL);
/* --- END SIGNAL HANDLERS --- */

//	update semaphore to signal that setup is done
	sem_lock(startup_sem_id, 0);

	while(1) {
		pause();
	}
	return 0;
}
