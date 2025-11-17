#include "../headers/common.h"
#include "../headers/atom.h"

pid_t this;
pid_t this_group;
int stats_shm_id;
int stats_sem_id;
int startup_sem_id;
reactor_stats * stats_shm;
int config_atomic_n_min;
int config_atomic_n_max;
int atomic_n;
int atomic_n_child;
char atomic_n_str[MAX_SNPRINTF_LEN];
char atomic_n_child_str[MAX_SNPRINTF_LEN];
struct timeval rng;
sigset_t critical_section_mask;
int max_atoms;

int generate_energy(int n1, int n2) {
	return n1 * n2 - (MAX(n1,n2));
}

void split_atom(void) {
	if(atomic_n <= config_atomic_n_min) {
		// dying
		sem_lock(stats_sem_id, SHM_NUCLEAR_WASTE_QUANTITY);
		stats_shm->nuclear_waste_quantity_current++;
		stats_shm->nuclear_waste_quantity_total++;
		sem_release(stats_sem_id, SHM_NUCLEAR_WASTE_QUANTITY);

		sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
		stats_shm->atoms_quantity_current--;
		sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);

		kill(this, SIGTERM);
	} else {
		// open pipe for child process
		int msg_pipe[2];
		pipe(msg_pipe);

		int pid = fork();
		switch(pid) {
			case -1:
				kill(this_group, SIGUSR1);	// this_group = master PID
				break;
			case 0:
				this = getpid();
				close(msg_pipe[WRITE_END]);
				read(msg_pipe[READ_END], atomic_n_str, sizeof(atomic_n_str));
				close(msg_pipe[READ_END]);

				atomic_n = atoi(atomic_n_str);
				// no need to snprintf, we do it during the read

				break;
			default:
				close(msg_pipe[READ_END]);
				gettimeofday(&rng, NULL);
				srand((unsigned int)rng.tv_usec);
				atomic_n_child = 1 + (rand() % atomic_n);
				snprintf(atomic_n_child_str, MAX_SNPRINTF_LEN, "%d", atomic_n_child);
				write(msg_pipe[WRITE_END], atomic_n_child_str, sizeof(atomic_n_child_str));
				close(msg_pipe[WRITE_END]);
				atomic_n -= atomic_n_child;
				int energy = generate_energy(atomic_n, atomic_n_child);

				sem_lock(stats_sem_id, SHM_ENERGY_PRODUCED);
				stats_shm->energy_produced_current += energy;
				stats_shm->energy_produced_total += energy;
				sem_release(stats_sem_id, SHM_ENERGY_PRODUCED);
				sem_lock(stats_sem_id, SHM_SPLITTING_QUANTITY);
				stats_shm->splitting_quantity_current++;
				stats_shm->splitting_quantity_total++;
				sem_release(stats_sem_id, SHM_SPLITTING_QUANTITY);
				sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
				stats_shm->atoms_quantity_current++;
				stats_shm->atoms_quantity_total++;
				sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);
				break;
		}
	}
}

void handle_signal(int signum) {
	switch(signum) {
		case SIGUSR2:
			//	activation
			sem_lock(stats_sem_id, SHM_ACTIVATION_QUANTITY);
			stats_shm->activation_quantity_current++;
			stats_shm->activation_quantity_total++;
			sem_release(stats_sem_id, SHM_ACTIVATION_QUANTITY);

			sem_lock(stats_sem_id, SHM_INHIBITOR_STATUS);
			int inhibitor_status = stats_shm->inhibitor_status;
			sem_release(stats_sem_id, SHM_INHIBITOR_STATUS);

			if(inhibitor_status == 1) {
				sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
				int current_atoms = stats_shm->atoms_quantity_current;
				sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);

				gettimeofday(&rng, NULL);
				srand((unsigned int)rng.tv_usec);
				// adaptive atoms generation - based on current n of atoms and max atoms that can be generated
				int n = rand() % (int)((double)max_atoms / (double)current_atoms);
				if(n == 0) {
					sem_lock(stats_sem_id, SHM_ATOMS_INHIBITED);
					stats_shm->atoms_inhibited_current++;
					stats_shm->atoms_inhibited_total++;
					sem_release(stats_sem_id, SHM_ATOMS_INHIBITED);
					atomic_n = -1;
				}
			}
			split_atom();
			break;
		case SIGTERM:
			shmdt(stats_shm);
			exit(EXIT_SUCCESS);
		default:
			break;
	}
}

int main(int argc, char** argv){
	this = getpid();
	this_group = atoi(argv[FORK_ATOM_PROCESS_GROUP]);
	setpgid(0, this_group);

	if(argc != FORK_ATOM_ARGUMENTS-1) {
		fprintf(stderr, "ERROR: wrong number of atom arguments\n");
		kill(this_group, SIGUSR2);
		exit(EXIT_FAILURE);
	}

	startup_sem_id = atoi(argv[FORK_COMMON_STARTUP_SEM_INDEX]);
	stats_shm_id = atoi(argv[FORK_COMMON_STATS_SHM_INDEX]);
	stats_sem_id = atoi(argv[FORK_COMMON_STATS_SEM_INDEX]);
	max_atoms = atoi(argv[FORK_COMMON_ATOMS_LIMIT]);

	stats_shm = shmat(stats_shm_id, NULL, 0);

	/* --- START ATOMIC NUMBER --- */
	config_atomic_n_min = atoi(argv[FORK_ATOM_MIN_ATOMIC_NUMBER]);
	config_atomic_n_max = atoi(argv[FORK_ATOM_MAX_ATOMIC_NUMBER]);

	gettimeofday(&rng, NULL);
	srand((unsigned int)rng.tv_usec);

	atomic_n = 1 + (rand() % config_atomic_n_max);
	snprintf(atomic_n_str, MAX_SNPRINTF_LEN, "%d", atomic_n);
	/* --- END ATOMIC NUMBER --- */

	/* --- START SIGNAL MASKS --- */
	sigemptyset(&critical_section_mask);
	sigaddset(&critical_section_mask, SIGUSR2);
	/* --- END SIGNAL MASKS --- */

/* --- START SIGNAL HANDLERS --- */
	struct sigaction sa = {
			.sa_handler = handle_signal,
			.sa_mask = critical_section_mask,
			.sa_flags = SA_RESTART
	};
	sigaction(SIGUSR2, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	struct sigaction child_sa = {
			.sa_handler = SIG_DFL,
			.sa_flags = SA_NOCLDWAIT
	};
	sigaction(SIGCHLD, &child_sa, NULL);
/* --- END SIGNAL HANDLERS --- */

//	update semaphore to signal that setup is done (only if it's one of the initial atoms)
	if(startup_sem_id != -1) {
		sem_lock(startup_sem_id, 0);
		snprintf(argv[FORK_COMMON_STARTUP_SEM_INDEX], MAX_SNPRINTF_LEN, "-1");
	}

	while(1) {
		pause();
	}
	return 0;
}
