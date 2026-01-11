#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "defs.h"
#include "helpers.h"

int main() {


	/*
	    1. Initialize a House structure.
	    2. Populate the House with rooms using the provided helper function.
	    3. Initialize all of the ghost data and hunters.
	    4. Create threads for the ghost and each hunter.
	    5. Wait for all threads to complete.
	    6. Print final results to the console:
	         - Type of ghost encountered.
	         - The reason that each hunter exited
	         - The evidence collected by each hunter and which ghost is represented by that evidence.
	    7. Clean up all dynamically allocated resources and call sem_destroy() on all semaphores.
	    */
	
    // R-23: Initialize house and populate rooms
    struct House house;
    house_init(&house);
    house_populate_rooms(&house);
    
    // R-24: Initialize ghost
    ghost_init(&house.ghost, &house);
    
    // R-25: Get hunter information from user
    printf("Ghost Hunt Simulation\n");
    printf("=====================\n\n");
    
    char input[MAX_HUNTER_NAME];
    while (1) {
        printf("Enter hunter name (or 'done' to finish): ");
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }
        
        // Remove newline
        input[strcspn(input, "\n")] = 0;
        
        if (strcmp(input, "done") == 0) {
            break;
        }
        
        if (strlen(input) == 0) {
            continue;
        }
        
        printf("Enter hunter ID: ");
        int id;
        if (scanf("%d", &id) != 1) {
            printf("Invalid ID\n");
            while (getchar() != '\n'); // clear input buffer
            continue;
        }
        while (getchar() != '\n'); // clear input buffer
        
        // Create and initialize hunter
        struct Hunter* hunter = malloc(sizeof(struct Hunter));
        hunter_init(hunter, input, id, house.starting_room, &house.case_file);
        hunter_array_append(&house.hunter_array, hunter);
        
        printf("Hunter '%s' (ID: %d) added!\n\n", input, id);
    }
    
    if (house.hunter_array.size == 0) {
        printf("No hunters added. Exiting.\n");
        house_cleanup(&house);
        return 0;
    }
    
    printf("\nStarting simulation with %d hunters...\n\n", house.hunter_array.size);
    
    // R-26: Create ghost thread
    pthread_t ghost_thread_id;
    pthread_create(&ghost_thread_id, NULL, ghost_thread, &house.ghost);
    
    // R-27: Create hunter threads
    pthread_t* hunter_threads = malloc(sizeof(pthread_t) * house.hunter_array.size);
    for (int i = 0; i < house.hunter_array.size; i++) {
        pthread_create(&hunter_threads[i], NULL, hunter_thread, house.hunter_array.hunters[i]);
    }
    
    // R-28: Wait for all threads to complete
    pthread_join(ghost_thread_id, NULL);
    for (int i = 0; i < house.hunter_array.size; i++) {
        pthread_join(hunter_threads[i], NULL);
    }
    free(hunter_threads);
    
    // R-29: Display results
    printf("\n");
    printf("===========================================\n");
    printf("           SIMULATION COMPLETE             \n");
    printf("===========================================\n\n");
    
    printf("Ghost Information:\n");
    printf("-----------------\n");
    printf("Ghost Type: %s\n", ghost_to_string(house.ghost.type));
    printf("Ghost Evidence: ");
    const enum EvidenceType* all_evidence;
    int evidence_count = get_all_evidence_types(&all_evidence);
    bool first = true;
    for (int i = 0; i < evidence_count; i++) {
        if (evidence_check((EvidenceByte)house.ghost.type, all_evidence[i])) {
            if (!first) printf(", ");
            printf("%s", evidence_to_string(all_evidence[i]));
            first = false;
        }
    }
    printf("\n\n");
    
    printf("Hunter Results:\n");
    printf("---------------\n");
    for (int i = 0; i < house.hunter_array.size; i++) {
        struct Hunter* h = house.hunter_array.hunters[i];
        printf("Hunter: %s (ID: %d)\n", h->name, h->id);
        printf("  Exit Reason: %s\n", exit_reason_to_string(h->exit_reason));
        printf("  Final Fear: %d/%d\n", h->fear, HUNTER_FEAR_MAX);
        printf("  Final Boredom: %d/%d\n", h->boredom, ENTITY_BOREDOM_MAX);
        printf("\n");
    }
    
    printf("Evidence Collected:\n");
    printf("-------------------\n");
    printf("Total Evidence: ");
    first = true;
    for (int i = 0; i < evidence_count; i++) {
        if (evidence_check(house.case_file.collected, all_evidence[i])) {
            if (!first) printf(", ");
            printf("%s", evidence_to_string(all_evidence[i]));
            first = false;
        }
    }
    printf("\n");
    
    printf("Evidence Count: %d/3\n", evidence_count_bits(house.case_file.collected));
    
    if (house.case_file.solved) {
        printf("Status: SOLVED!\n");
        
        // Determine which ghost the evidence matches
        const enum GhostType* all_ghosts;
        int ghost_count = get_all_ghost_types(&all_ghosts);
        
        printf("Identified Ghost Type: ");
        bool found = false;
        for (int i = 0; i < ghost_count; i++) {
            if ((EvidenceByte)all_ghosts[i] == house.case_file.collected) {
                printf("%s\n", ghost_to_string(all_ghosts[i]));
                found = true;
                break;
            }
        }
        if (!found) {
            printf("Unknown (evidence doesn't match any ghost type)\n");
        }
    } else {
        printf("Status: UNSOLVED\n");
    }
    
    printf("\n===========================================\n\n");
    
    // R-30 & R-7: Cleanup
    house_cleanup(&house);
    
    return 0;
}
