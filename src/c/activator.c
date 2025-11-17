#include "../headers/common.h"
#include "../headers/activator.h"

pid_t this;
pid_t this_group;
pid_t master;
int stats_shm_id;
int stats_sem_id;
int startup_sem_id;
reactor_stats * stats_shm;
timer_t timer_id;
long int config_step;
long int time_left;
sigset_t critical_section_mask;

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
			kill(-(master), SIGUSR2);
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

	if(argc != FORK_ACTIVATOR_ARGUMENTS-1) {
		fprintf(stderr, "ERROR: wrong number of activator arguments\n");
		kill(master, SIGUSR2);
		exit(EXIT_FAILURE);
	}

	startup_sem_id = atoi(argv[FORK_COMMON_STARTUP_SEM_INDEX]);
	stats_shm_id = atoi(argv[FORK_COMMON_STATS_SHM_INDEX]);
	stats_sem_id = atoi(argv[FORK_COMMON_STATS_SEM_INDEX]);

	stats_shm = shmat(stats_shm_id, NULL, 0);

	config_step = atoi(getenv("STEP_ATTIVATORE"));
	time_left = config_step;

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
/* --- END SIGNAL HANDLERS --- */

	timer_create(CLOCK_REALTIME, NULL, &timer_id);

//	update semaphore to signal that setup is done
	sem_lock(startup_sem_id, 0);

	while(1) {
		pause();
	}

	return 0;
}
