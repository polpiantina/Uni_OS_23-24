#include "../headers/common.h"
#include "../headers/master.h"

pid_t this;
pid_t this_group;
pid_t supplyPID;
pid_t activatorPID;
pid_t inhibitorPID;
pid_t dummyPID;
int stats_shm_id;
int stats_sem_id;
int startup_sem_id;
int atoms_limit;
char stats_shm_id_str[MAX_SNPRINTF_LEN];
char stats_sem_id_str[MAX_SNPRINTF_LEN];
char startup_sem_id_str[MAX_SNPRINTF_LEN];
char atoms_limit_str[MAX_SNPRINTF_LEN];
reactor_stats * stats_shm;
timer_t timer_id;
long int time_left;
char **config;
int config_energy_demand;
int config_energy_explode_threshold;
int day;
int interrupt;
int printinfo;
int error;
sigset_t critical_section_mask;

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
int inhibitor_status;
int energy_available;
int energy_consumed_current;
int energy_consumed_total;
int atoms_inhibited_current;
int atoms_inhibited_total;

static int read_config_info(FILE * configFile) {
	int character=0, i=0, var=0, state;
	char buffer[40];
	char* line;

	while(character != EOF) {
		state = 0;
		do {
			character = fgetc(configFile);
			switch(state) {
				case 0:
					if(isalpha(character) != 0 || character == '_')
						buffer[i] = (char) character;
					else if(character == '\t') {
						buffer[i] = '=';
						state = 1;
					}
					i++;
					break;
				case 1:
					if(isdigit(character) != 0 && character != EOF) {
						buffer[i] = (char) character;
						i++;
					} else if(character == '\n' || character == EOF) {
						buffer[i] = '\0';

						line = (char*) malloc(strlen(buffer) + 1);
						memset(line, 0, strlen(buffer) + 1);
						strcpy(line, buffer);

						putenv(line);
						*(config + var) = line;
						var++;
						state = 2;
						i = 0;
						if(var == CONFIG_SIZE) {
							character = EOF;
							*(config + var) = NULL;
						}
					}
					break;
				default:
					break;
			}
		} while(state != 2);
	}
	printf("end of config read\n");
	return 0;
}

void print_PIDs(void) {
	printf("--- START OF CONTROL PRINT ---\n");
	printf("master PID -> %d\n", this);
	printf("master group -> %d\n", this_group);
	printf("activator PID -> %d\n", activatorPID);
	printf("activator group -> %d\n", getpgid(activatorPID));
	printf("inhibitor PID -> %d\n", inhibitorPID);
	printf("inhibitor group -> %d\n", getpgid(inhibitorPID));
	printf("supply PID -> %d\n", supplyPID);
	printf("supply group -> %d\n", getpgid(supplyPID));
	printf("atoms group -> %d\n", this);
	printf("--- END OF CONTROL PRINT ---\n");
}

void free_memory(void) {
	timer_delete(timer_id);
	// if PIDs haven't been initialized yet, don't send signals
	if(activatorPID != -1)
		kill(activatorPID, SIGTERM);
	if(inhibitorPID != -1)
		kill(inhibitorPID, SIGTERM);
	if(supplyPID != -1)
		kill(supplyPID, SIGTERM);
	if(dummyPID != -1)
		kill(dummyPID, SIGTERM);
	// terminate all atoms
	kill(-(this), SIGTERM);

	shmdt(stats_shm);
	shmctl(stats_shm_id, IPC_RMID, NULL);
	semctl(startup_sem_id, 1000, IPC_RMID);
	semctl(stats_sem_id, 1000, IPC_RMID);

	for(int i=0; i<CONFIG_SIZE; i++)
		free(*(config + i));
	free(config);
}

void end_simulation(int mode) {
//	if(mode != TERM_ERROR)

	kill(activatorPID, SIGINT);
	kill(supplyPID, SIGINT);

	switch(mode) {
		case TERM_TIMEOUT:
			WRITE("\n--- SIMULATION ENDED BY TIMER ---\n\n");
			break;
		case TERM_EXPLODE:
			WRITE("\n--- REACTOR EXPLOSION ---\n\n");
			break;
		case TERM_BLACKOUT:
			WRITE("\n--- SYSTEM BLACKOUT ---\n\n");
			break;
		case TERM_MELTDOWN:
			WRITE("\n--- SYSTEM MELTDOWN ---\n\n");
			break;
		case TERM_ERROR:
			WRITE("\n--- ERROR DURING SIMULATION ---\n\n");
			break;
		case TERM_KEYBOARD_INTERRUPT:
			WRITE("\n--- SIMULATION ENDED BY KEYBOARD INTERRUPT ---\n\n");
			break;
	}

	free_memory();

	LASTCOMPILE
	exit(EXIT_SUCCESS);
}

void print_simulation_information(void) {

	/* --- START OF SHM MANIPULATION --- */
	sigprocmask(SIG_BLOCK, &critical_section_mask, NULL);

	sem_lock(stats_sem_id, SHM_ENERGY_PRODUCED);
	energy_produced_current = stats_shm->energy_produced_current;
	energy_produced_total = stats_shm->energy_produced_total;
	stats_shm->energy_produced_current = 0;
	sem_release(stats_sem_id, SHM_ENERGY_PRODUCED);

	sem_lock(stats_sem_id, SHM_ENERGY_AVAILABLE);
	stats_shm->energy_available += energy_produced_current;
	energy_consumed_current = MIN(stats_shm->energy_available, config_energy_demand);
	energy_consumed_total += energy_consumed_current;
	stats_shm->energy_available -= energy_consumed_current;
	energy_available = stats_shm->energy_available;
	sem_release(stats_sem_id, SHM_ENERGY_AVAILABLE);

	sem_release(stats_sem_id, SHM_INHIBITOR_SYNC);
	// let inhibitor he can start working, then wait until it's done
	//	signal time to inhibitor
	kill(inhibitorPID, SIGUSR1);
	sem_wait(stats_sem_id, SHM_INHIBITOR_SYNC);
	sem_lock(stats_sem_id, SHM_ENERGY_ABSORBED);
	energy_absorbed_current = stats_shm->energy_absorbed_current;
	energy_absorbed_total = stats_shm->energy_absorbed_total;
	stats_shm->energy_absorbed_current = 0;
	sem_release(stats_sem_id, SHM_ENERGY_ABSORBED);

	sem_lock(stats_sem_id, SHM_ENERGY_AVAILABLE);
	stats_shm->energy_available -= energy_absorbed_current;
	energy_available = stats_shm->energy_available;
	sem_release(stats_sem_id, SHM_ENERGY_AVAILABLE);

	sem_lock(stats_sem_id, SHM_INHIBITOR_STATUS);
	inhibitor_status = stats_shm->inhibitor_status;
	sem_release(stats_sem_id, SHM_INHIBITOR_STATUS);

	sem_lock(stats_sem_id, SHM_ACTIVATION_QUANTITY);
	activation_quantity_current = stats_shm->activation_quantity_current;
	activation_quantity_total = stats_shm->activation_quantity_total;
	stats_shm->activation_quantity_current = 0;
	sem_release(stats_sem_id, SHM_ACTIVATION_QUANTITY);

	sem_lock(stats_sem_id, SHM_SPLITTING_QUANTITY);
	splitting_quantity_current = stats_shm->splitting_quantity_current;
	splitting_quantity_total = stats_shm->splitting_quantity_total;
	stats_shm->splitting_quantity_current = 0;
	sem_release(stats_sem_id, SHM_SPLITTING_QUANTITY);

	sem_lock(stats_sem_id, SHM_NUCLEAR_WASTE_QUANTITY);
	nuclear_waste_quantity_current = stats_shm->nuclear_waste_quantity_current;
	nuclear_waste_quantity_total = stats_shm->nuclear_waste_quantity_total;
	stats_shm->nuclear_waste_quantity_current = 0;
	sem_release(stats_sem_id, SHM_NUCLEAR_WASTE_QUANTITY);

	sem_lock(stats_sem_id, SHM_ATOMS_QUANTITY);
	atoms_quantity_current = stats_shm->atoms_quantity_current;
	atoms_quantity_total = stats_shm->atoms_quantity_total;
	sem_release(stats_sem_id, SHM_ATOMS_QUANTITY);

	sem_lock(stats_sem_id, SHM_ATOMS_INHIBITED);
	atoms_inhibited_current = stats_shm->atoms_inhibited_current;
	atoms_inhibited_total = stats_shm->atoms_inhibited_total;
	stats_shm->atoms_inhibited_current = 0;
	sem_release(stats_sem_id, SHM_ATOMS_INHIBITED);

	sigprocmask(SIG_UNBLOCK, &critical_section_mask, NULL);
	/* --- END OF SHM MANIPULATION --- */

	/* --- START OF LOG PRINT --- */

//	system("clear");

//			print_config();
//			print_PIDs();

	printf("End of cycle %2d of simulation\n", day);
	printf("--- LAST SECOND INFO ---\n");

	printf("[ATOMS QUANTITY] Current -> %d\n", atoms_quantity_current);
	printf("[ATOMS QUANTITY] Total -> %d\n", atoms_quantity_total);
	printf("[ENERGY AVAILABLE] Current -> %d\n", energy_available);
	printf("[INHIBITOR] ");
	if(inhibitor_status)
		printf("Online :)\n");
	else
		printf("Offline :(\n");
	printf("---\n");
	printf("[ACTIVATION QUANTITY] Current -> %d\n", activation_quantity_current);
	printf("[ACTIVATION QUANTITY] Total -> %d\n", activation_quantity_total);
	printf("[SPLITTING QUANTITY] Current -> %d\n", splitting_quantity_current);
	printf("[SPLITTING QUANTITY] Total -> %d\n", splitting_quantity_total);
	printf("[ENERGY PRODUCED] Current -> %d\n", energy_produced_current);
	printf("[ENERGY PRODUCED] Total -> %d\n", energy_produced_total);
	printf("[ENERGY CONSUMED] Current -> %d\n", energy_consumed_current);
	printf("[ENERGY CONSUMED] Total -> %d\n", energy_consumed_total);
	printf("[NUCLEAR WASTE QUANTITY] Current -> %d\n", nuclear_waste_quantity_current);
	printf("[NUCLEAR WASTE QUANTITY] Total -> %d\n", nuclear_waste_quantity_total);
	printf("[ENERGY ABSORBED] Current -> %d\n", energy_absorbed_current);
	printf("[ENERGY ABSORBED] Total -> %d\n", energy_absorbed_total);
	printf("[ATOMS INHIBITED] Current -> %d\n", atoms_inhibited_current);
	printf("[ATOMS INHIBITED] Total -> %d\n", atoms_inhibited_total);
	printf("--- END OF INFO ---\n");

	if(energy_consumed_current < config_energy_demand)
		end_simulation(TERM_BLACKOUT);
	if(energy_available > config_energy_explode_threshold)
		end_simulation(TERM_EXPLODE);
}

void toggle_inhibitor(void) {
	WRITE("\n---\nChoose action: (Option 2 is default)\n1 - Toggle Inhibitor\n2 - Interrupt execution\n");
	int choice = getc(stdin);
	switch(choice) {
		case '1':
			kill(activatorPID, SIGUSR1);
			kill(supplyPID, SIGUSR1);
			kill(inhibitorPID, SIGUSR2);
			break;
		default:
			end_simulation(TERM_KEYBOARD_INTERRUPT);
	}
	set_custom_timer(timer_id, (unsigned int) time_left, DAY_NSEC);
	int c;
	while((c = getc(stdin)) != '\n' && c != EOF);
	time_left = -1;
}

void handle_signal(int signum) {
	int pid_child;
	int status;
	switch(signum) {
		case SIGINT:
			if(time_left == -1) {
				kill(activatorPID, SIGINT);
				kill(supplyPID, SIGINT);
				time_left = set_custom_timer(timer_id, 0, 0);
				interrupt = 1;
			}
			break;
		case SIGALRM:
			printinfo = 1;
			day++;
			break;
		case SIGUSR1:
			end_simulation(TERM_MELTDOWN);
			break;
		case SIGTERM:
//		case SIGKILL:
		case SIGQUIT:
		case SIGUSR2:
			if(error) {
				error = 0;
				end_simulation(TERM_ERROR);
			}
			break;
		case SIGCHLD:
			pid_child = wait(&status);
			if((pid_child == activatorPID || pid_child == supplyPID || pid_child == inhibitorPID || pid_child == dummyPID) && WIFSIGNALED(status))
				switch(WTERMSIG(status)) {
					case SIGKILL:
					case SIGTERM:
					case SIGQUIT:
						if(error)
							end_simulation(TERM_ERROR);
				}
			break;
		default:
			break;
	}
}

int main(int argc, char** argv){
	this = getpid();
	this_group = getpgrp();
	error = 1;
	supplyPID = activatorPID = inhibitorPID = dummyPID = -1;

	if(argc != 2) {
		fprintf(stderr, "ERROR: wrong number of supply arguments\n");
		end_simulation(TERM_ERROR);
	}

	char this_str[MAX_SNPRINTF_LEN];
	char this_group_str[MAX_SNPRINTF_LEN];
	snprintf(this_str, MAX_SNPRINTF_LEN, "%d", this);
	snprintf(this_group_str, MAX_SNPRINTF_LEN, "%d", this_group);

	FILE* configFile;
	config = (char**) malloc((CONFIG_SIZE+1) * sizeof(char*));
	memset(config, 0, (CONFIG_SIZE+1) * sizeof(char*));

	configFile = fopen(argv[1], "r");
	if(configFile == NULL) {
		fprintf(stderr, "ERROR: config file missing\n");
		exit(EXIT_FAILURE);
	}
	read_config_info(configFile);
	fclose(configFile);

	int config_atoms_init = atoi(getenv("N_ATOMI_INIT"));
	config_energy_demand = atoi(getenv("ENERGY_DEMAND"));
	config_energy_explode_threshold = atoi(getenv("ENERGY_EXPLODE_THRESHOLD"));

/* --- START ATOMS LIMIT --- */
	int dtm;
	FILE* dtmPipe = popen("systemctl show --property DefaultTasksMax", "r");
	fscanf(dtmPipe, "DefaultTasksMax=%d\n", &dtm);

	struct rlimit rlim;
	if(getrlimit(RLIMIT_NPROC, &rlim) == -1) {
		fprintf(stderr, "ERROR: couldn't get RLIMIT_NPROC\n");
		exit(EXIT_FAILURE);
	}
	int rlimit_nproc = (int)rlim.rlim_cur;

	atoms_limit = MIN(dtm, rlimit_nproc);
	snprintf(atoms_limit_str, MAX_SNPRINTF_LEN, "%d", atoms_limit);
/* --- END ATOMS LIMIT --- */

	startup_sem_id = semget(IPC_PRIVATE, 1, 0666 | IPC_CREAT);
	snprintf(startup_sem_id_str, MAX_SNPRINTF_LEN, "%d", startup_sem_id);
	sem_set(startup_sem_id, 0, (config_atoms_init + 4));

	stats_shm_id = shmget(IPC_PRIVATE, sizeof(reactor_stats), 0600);
	snprintf(stats_shm_id_str, MAX_SNPRINTF_LEN, "%d", stats_shm_id);
	stats_shm = shmat(stats_shm_id, NULL, 0);

	stats_sem_id = semget(IPC_PRIVATE, SHM_SEMAPHORES_QUANTITY, 0666 | IPC_CREAT);
	snprintf(stats_sem_id_str, MAX_SNPRINTF_LEN, "%d", stats_sem_id);
	sem_set(stats_sem_id, SHM_INHIBITOR_SYNC, 0);
	//	inhibitor_sync starts as 0 due to get correct interaction between master-inhibitor
	sem_set(stats_sem_id, SHM_ENERGY_ABSORBED, 1);
	sem_set(stats_sem_id, SHM_ENERGY_PRODUCED, 1);
	sem_set(stats_sem_id, SHM_SPLITTING_QUANTITY, 1);
	sem_set(stats_sem_id, SHM_INHIBITOR_STATUS, 1);
	sem_set(stats_sem_id, SHM_NUCLEAR_WASTE_QUANTITY, 1);
	sem_set(stats_sem_id, SHM_ATOMS_QUANTITY, 1);
	sem_set(stats_sem_id, SHM_ACTIVATION_QUANTITY, 1);
	sem_set(stats_sem_id, SHM_ENERGY_AVAILABLE, 1);
	sem_set(stats_sem_id, SHM_ATOMS_INHIBITED, 1);

/* --- START SHM INITIALIZATION --- */
/* --- START CHOICE --- */
	printf("Do you want the inhibitor to be active? (y/N)\n");
	int inhibit = getc(stdin);
	if(inhibit != 10) {
		int c;
		while((c = getc(stdin)) != '\n' && c != EOF);
	}
	stats_shm->inhibitor_status = (int)inhibit % 2;	// y -> 1, n -> 0
/* --- END CHOICE --- */
	stats_shm->atoms_quantity_current = 0;
	stats_shm->atoms_quantity_total = 0;
	stats_shm->activation_quantity_current = 0;
	stats_shm->activation_quantity_total = 0;
	stats_shm->splitting_quantity_current = 0;
	stats_shm->splitting_quantity_total = 0;
	stats_shm->energy_produced_current = 0;
	stats_shm->energy_produced_total = 0;
	stats_shm->nuclear_waste_quantity_current = 0;
	stats_shm->nuclear_waste_quantity_total = 0;
	stats_shm->energy_absorbed_current = 0;
	stats_shm->energy_absorbed_total = 0;
	stats_shm->atoms_inhibited_current = 0;
	stats_shm->atoms_inhibited_total = 0;
	stats_shm->energy_available = 0;
/* --- END SHM INITIALIZATION --- */

/* --- START SIGNAL MASKS --- */
	sigemptyset(&critical_section_mask);
	sigaddset(&critical_section_mask, SIGINT);
	sigaddset(&critical_section_mask, SIGALRM);
	sigaddset(&critical_section_mask, SIGUSR1);
	sigaddset(&critical_section_mask, SIGUSR2);
/* --- END SIGNAL MASKS --- */

/* --- START SIGNAL HANDLERS --- */
	struct sigaction sa = {
			.sa_handler = handle_signal,
			.sa_mask = critical_section_mask,
			.sa_flags = SA_RESTART
	};
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGALRM, &sa, NULL);
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGUSR2, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);
//	sigaction(SIGKILL, &sa, NULL);	// doesn't get handled
	sigaction(SIGQUIT, &sa, NULL);

	struct sigaction child_sa = {
			.sa_handler = handle_signal,
			.sa_flags = SA_NODEFER
	};
	sigaction(SIGCHLD, &child_sa, NULL);
/* --- END SIGNAL HANDLERS --- */

/* --- START INHIBITOR --- */
	char * inhibitor_arguments[FORK_INHIBITOR_ARGUMENTS];

	inhibitor_arguments[FORK_COMMON_FILENAME] = "bin/inhibitor";
	inhibitor_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	inhibitor_arguments[FORK_COMMON_STATS_SHM_INDEX] = stats_shm_id_str;
	inhibitor_arguments[FORK_COMMON_STATS_SEM_INDEX] = stats_sem_id_str;
	inhibitor_arguments[FORK_INHIBITOR_ARGUMENTS-1] = NULL;

	inhibitorPID = fork_process(inhibitor_arguments, config, this);
/* --- END INHIBITOR --- */

/* --- START DUMMY --- */
	char * dummy_arguments[FORK_DUMMY_ARGUMENTS];

	dummy_arguments[FORK_COMMON_FILENAME] = "bin/dummy";
	dummy_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	dummy_arguments[FORK_DUMMY_ARGUMENTS-1] = NULL;

	setpgid(0, this);
	dummyPID = fork_process(dummy_arguments, config, this);
	setpgid(0, this_group);
/* --- END DUMMY --- */

/* --- START SUPPLY --- */
	char * supply_arguments[FORK_SUPPLY_ARGUMENTS];

	supply_arguments[FORK_COMMON_FILENAME] = "bin/supply";
	supply_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	supply_arguments[FORK_COMMON_STATS_SHM_INDEX] = stats_shm_id_str;
	supply_arguments[FORK_COMMON_STATS_SEM_INDEX] = stats_sem_id_str;
	supply_arguments[FORK_COMMON_ATOMS_LIMIT] = atoms_limit_str;
	supply_arguments[FORK_SUPPLY_ARGUMENTS-1] = NULL;

	supplyPID = fork_process(supply_arguments, config, this);
/* --- END SUPPLY --- */

/* --- START ACTIVATOR --- */
	char * activator_arguments[FORK_ACTIVATOR_ARGUMENTS];

	activator_arguments[FORK_COMMON_FILENAME] = "bin/activator";
	activator_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	activator_arguments[FORK_COMMON_STATS_SHM_INDEX] = stats_shm_id_str;
	activator_arguments[FORK_COMMON_STATS_SEM_INDEX] = stats_sem_id_str;
	activator_arguments[FORK_ACTIVATOR_ARGUMENTS-1] = NULL;

	activatorPID = fork_process(activator_arguments, config, this);
/* --- END ACTIVATOR --- */

/* --- START INITIAL ATOMS --- */
	char * atom_arguments[FORK_ATOM_ARGUMENTS];
	char config_atomic_number_min_str[MAX_SNPRINTF_LEN];
	char config_atomic_number_max_str[MAX_SNPRINTF_LEN];

	snprintf(config_atomic_number_min_str, MAX_SNPRINTF_LEN, "%d", atoi(getenv("MIN_N_ATOMICO")));
	snprintf(config_atomic_number_max_str, MAX_SNPRINTF_LEN, "%d", atoi(getenv("MAX_N_ATOMICO")));

	atom_arguments[FORK_COMMON_FILENAME] = "bin/atom";
	atom_arguments[FORK_COMMON_STARTUP_SEM_INDEX] = startup_sem_id_str;
	atom_arguments[FORK_COMMON_STATS_SHM_INDEX] = stats_shm_id_str;
	atom_arguments[FORK_COMMON_STATS_SEM_INDEX] = stats_sem_id_str;
	atom_arguments[FORK_COMMON_ATOMS_LIMIT] = atoms_limit_str;
	atom_arguments[FORK_ATOM_PROCESS_GROUP] = this_str;
	atom_arguments[FORK_ATOM_MIN_ATOMIC_NUMBER] = config_atomic_number_min_str;
	atom_arguments[FORK_ATOM_MAX_ATOMIC_NUMBER] = config_atomic_number_max_str;
	atom_arguments[FORK_ATOM_ARGUMENTS-1] = NULL;

	// inhibitor status could have changed in theory - we're not dealing with that very specific case
	int atoms_to_generate = inhibitor_status ? MIN(config_atoms_init, atoms_limit) : config_atoms_init;
	generate_atoms(atoms_to_generate, atom_arguments, this);
	stats_shm->atoms_quantity_current += atoms_to_generate;
	stats_shm->atoms_quantity_total += atoms_to_generate;
/* --- END INITIAL ATOMS --- */

	timer_create(CLOCK_REALTIME, NULL, &timer_id);

	sem_wait(startup_sem_id, 0);
//	wait on an init semaphore (depends on number of init_atoms)

/* --- START OF SIMULATION --- */
	set_custom_timer(timer_id, DAY_NSEC, DAY_NSEC);

//	tell processes with independent timers that the simulation is starting
	kill(activatorPID, SIGUSR1);
	kill(supplyPID, SIGUSR1);

	day = 0;
	energy_available = 0;
	energy_consumed_current = 0;
	energy_consumed_total = 0;
	printinfo = 0;
	interrupt = 0;
	time_left = -1;
	int config_duration = atoi(getenv("SIM_DURATION"));

	printf("Simulation started!\n");

	while(day < config_duration) {
		pause();
		if(interrupt) {
			toggle_inhibitor();
			interrupt = 0;
		}
		if(printinfo) {
			print_simulation_information();
			printinfo = 0;
		}
	}

/* --- END OF SIMULATION --- */
	set_custom_timer(timer_id, 0, 0);

	end_simulation(TERM_TIMEOUT);

	return 0;
}
