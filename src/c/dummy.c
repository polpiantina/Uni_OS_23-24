#include "../headers/common.h"

pid_t this;
pid_t this_group;
pid_t master;
int startup_sem_id;
sigset_t critical_section_mask;

void handle_signal(int signum) {
	switch(signum) {
		case SIGTERM:
//		case SIGKILL:
		case SIGQUIT:
			kill(master, SIGUSR2);
			exit(EXIT_SUCCESS);
		default:
			break;
	}
}

int main(int argc, char** argv){
	this = getpid();
	this_group = getpgrp();
	master = getppid();

	if(argc != FORK_DUMMY_ARGUMENTS-1) {
		fprintf(stderr, "ERROR: wrong number of dummy arguments\n");
		kill(master, SIGUSR2);
		exit(EXIT_FAILURE);
	}

	startup_sem_id = atoi(argv[FORK_COMMON_STARTUP_SEM_INDEX]);

/* --- START SIGNAL MASKS --- */
	sigemptyset(&critical_section_mask);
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
