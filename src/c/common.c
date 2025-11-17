#include <stdio.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/sem.h>
#include <errno.h>
#include "../headers/common.h"

union semun {
	int val;
	struct semid_ds *buf;
	unsigned short  *array;
} arg;

long int set_custom_timer(timer_t timer_id, unsigned int nanoseconds_init, unsigned int nanoseconds_interval) {
	struct itimerspec new, old;

	new.it_value.tv_sec = nanoseconds_init / 1000000000;
	new.it_value.tv_nsec = nanoseconds_init % 1000000000;
	new.it_interval.tv_sec = nanoseconds_interval / 1000000000;
	new.it_interval.tv_nsec = nanoseconds_interval % 1000000000;

	if (timer_settime(timer_id, 0, &new, &old) < 0)
		return 0;
	else
		return old.it_value.tv_sec * 1000000000 + old.it_value.tv_nsec;
}

void print_config(void) {
	printf("--- Start of config ---\n");
	printf("SIM_DURATION -------------> %s\n", getenv("SIM_DURATION"));
	printf("ENERGY_DEMAND ------------> %s\n", getenv("ENERGY_DEMAND"));
	printf("N_ATOMI_INIT -------------> %s\n", getenv("N_ATOMI_INIT"));
	printf("N_ATOMI_NEW --------------> %s\n", getenv("N_ATOMI_NEW"));
	printf("STEP_ATTIVATORE ----------> %s\n", getenv("STEP_ATTIVATORE"));
	printf("STEP_ALIMENTAZIONE -------> %s\n", getenv("STEP_ALIMENTAZIONE"));
	printf("MAX_N_ATOMICO ------------> %s\n", getenv("MAX_N_ATOMICO"));
	printf("MIN_N_ATOMICO ------------> %s\n", getenv("MIN_N_ATOMICO"));
	printf("ENERGY_EXPLODE_THRESHOLD -> %s\n", getenv("ENERGY_EXPLODE_THRESHOLD"));
	printf("--- End of config ---\n");
}

int fork_process(char** arguments, char** config, pid_t master) {
	int pid = fork();
	switch(pid) {
		case -1:
			kill(master, SIGUSR1);
			break;
		case 0:
			if(execve(arguments[FORK_COMMON_FILENAME], arguments, config) == -1) {
				fprintf(stderr, "ERROR: execve broken\n");
				kill(master, SIGUSR2);
			}
			exit(EXIT_FAILURE);
		default:
			break;
	}
	return pid;
}


void generate_atoms(int quantity, char** atom_arguments, pid_t master) {
	for(int i = 0; i < quantity; i++){
		int atom = fork_process(atom_arguments, NULL, master);
		setpgid(atom, atoi(atom_arguments[FORK_ATOM_PROCESS_GROUP]));
	}
}

void sem_set(int id, int index, int value){
	union semun sem_union;
	sem_union.val = value;
	if(semctl(id, index, SETVAL, sem_union) == -1) {
		printf("Error in SEM setting:%s;\n", strerror(errno));
		exit(EXIT_FAILURE);
	}
}

void sem_lock(int id, short unsigned int index){
	struct sembuf sops_decrement;
	sops_decrement.sem_num = index;
	sops_decrement.sem_flg = SEM_UNDO;
	sops_decrement.sem_op = -1;
	if(semop(id, &sops_decrement, 1) == -1) {
		switch (errno) {
			case EIDRM:
				exit(EXIT_SUCCESS);
				break;
			case EINTR:
//				WRITE("Retrying...\n");
				break;
			default:
				printf("Error in SEM lock:%s;\n", strerror(errno));
				exit(EXIT_FAILURE);
		}
	}
}

void sem_release(int id, short unsigned int index){
	struct sembuf sops_increment;
	sops_increment.sem_num = index;
	sops_increment.sem_flg = SEM_UNDO;
	sops_increment.sem_op = 1;
	if(semop(id, &sops_increment, 1) == -1) {
		switch (errno) {
			case EIDRM:
				exit(EXIT_SUCCESS);
				break;
			default:
				printf("Error in SEM release:%s;\n",strerror(errno));
				exit(EXIT_FAILURE);
		}
	}
}

void sem_wait(int id, short unsigned int index){
	struct sembuf sops_wait;
	sops_wait.sem_num = index;
	sops_wait.sem_flg = 0;
	sops_wait.sem_op = 0;
	if(semop(id, &sops_wait, 1) == -1) {
		printf("Error in SEM wait:%s;\n",strerror(errno));
		exit(EXIT_FAILURE);
	}
}
