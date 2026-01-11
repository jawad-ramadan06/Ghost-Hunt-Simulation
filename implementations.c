#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "defs.h"
#include "helpers.h"

// ==================== EVIDENCE FUNCTIONS ====================

bool evidence_check(EvidenceByte evidence, enum EvidenceType type) {
    return (evidence & type) != 0;
}

void evidence_set(EvidenceByte* evidence, enum EvidenceType type) {
    *evidence |= type;
}

void evidence_clear(EvidenceByte* evidence, enum EvidenceType type) {
    *evidence &= ~type;
}

int evidence_count_bits(EvidenceByte evidence) {
    int count = 0;
    while (evidence) {
        count += evidence & 1;
        evidence >>= 1;
    }
    return count;
}

// ==================== CASEFILE FUNCTIONS ====================

void casefile_init(struct CaseFile* cf) {
    cf->collected = 0;
    cf->solved = false;
    sem_init(&cf->mutex, 0, 1);
}

void casefile_add_evidence(struct CaseFile* cf, enum EvidenceType evidence) {
    sem_wait(&cf->mutex);
    evidence_set(&cf->collected, evidence);
    if (evidence_count_bits(cf->collected) >= 3) {
        cf->solved = true;
    }
    sem_post(&cf->mutex);
}

void casefile_cleanup(struct CaseFile* cf) {
    sem_destroy(&cf->mutex);
}

// ==================== ROOM STACK FUNCTIONS ====================

void stack_init(RoomStack* stack) {
    stack->head = NULL;
}

void stack_push(RoomStack* stack, struct Room* room) {
    RoomNode* node = malloc(sizeof(RoomNode));
    node->room = room;
    node->next = stack->head;
    stack->head = node;
}

struct Room* stack_pop(RoomStack* stack) {
    if (stack->head == NULL) {
        return NULL;
    }
    RoomNode* node = stack->head;
    struct Room* room = node->room;
    stack->head = node->next;
    free(node);
    return room;
}

void stack_clear(RoomStack* stack) {
    while (stack->head != NULL) {
        stack_pop(stack);
    }
}

// ==================== ROOM FUNCTIONS ====================

void room_init(struct Room* room, const char* name, bool is_exit) {
    strncpy(room->name, name, MAX_ROOM_NAME - 1);
    room->name[MAX_ROOM_NAME - 1] = '\0';
    room->connection_count = 0;
    room->ghost = NULL;
    room->hunter_count = 0;
    room->is_exit = is_exit;
    room->evidence = 0;
    sem_init(&room->mutex, 0, 1);
}

void room_connect(struct Room* a, struct Room* b) {
    if (a->connection_count < MAX_CONNECTIONS) {
        a->connections[a->connection_count++] = b;
    }
    if (b->connection_count < MAX_CONNECTIONS) {
        b->connections[b->connection_count++] = a;
    }
}

bool room_add_hunter(struct Room* room, struct Hunter* hunter) {
    if (room->hunter_count >= MAX_ROOM_OCCUPANCY) {
        return false;
    }
    room->hunters[room->hunter_count++] = hunter;
    return true;
}

void room_remove_hunter(struct Room* room, struct Hunter* hunter) {
    for (int i = 0; i < room->hunter_count; i++) {
        if (room->hunters[i] == hunter) {
            for (int j = i; j < room->hunter_count - 1; j++) {
                room->hunters[j] = room->hunters[j + 1];
            }
            room->hunter_count--;
            return;
        }
    }
}

void room_add_evidence(struct Room* room, enum EvidenceType evidence) {
    evidence_set(&room->evidence, evidence);
}

void room_cleanup(struct Room* room) {
    sem_destroy(&room->mutex);
}

// ==================== HUNTER ARRAY FUNCTIONS ====================

void hunter_array_init(HunterArray* arr) {
    arr->size = 0;
    arr->capacity = 1;
    arr->hunters = malloc(sizeof(struct Hunter*) * arr->capacity);
}

void hunter_array_append(HunterArray* arr, struct Hunter* hunter) {
    if (arr->size >= arr->capacity) {
        arr->capacity *= 2;
        arr->hunters = realloc(arr->hunters, sizeof(struct Hunter*) * arr->capacity);
    }
    arr->hunters[arr->size++] = hunter;
}

void hunter_array_cleanup(HunterArray* arr) {
    for (int i = 0; i < arr->size; i++) {
        hunter_cleanup(arr->hunters[i]);
        free(arr->hunters[i]);
    }
    free(arr->hunters);
}

// ==================== HUNTER FUNCTIONS ====================

void hunter_init(struct Hunter* hunter, const char* name, int id, struct Room* start_room, struct CaseFile* cf) {
    strncpy(hunter->name, name, MAX_HUNTER_NAME - 1);
    hunter->name[MAX_HUNTER_NAME - 1] = '\0';
    hunter->id = id;
    hunter->room = start_room;
    hunter->case_file = cf;
    
    const enum EvidenceType* all_evidence;
    int count = get_all_evidence_types(&all_evidence);
    hunter->device = all_evidence[rand_int_threadsafe(0, count)];
    
    stack_init(&hunter->breadcrumbs);
    hunter->fear = 0;
    hunter->boredom = 0;
    hunter->exited = false;
    hunter->returning_to_van = false;
    hunter->exit_reason = LR_BORED;
    
    log_hunter_init(id, start_room->name, name, hunter->device);
}

void hunter_cleanup(struct Hunter* hunter) {
    stack_clear(&hunter->breadcrumbs);
}

// Helper function to safely lock two rooms in consistent order
void lock_rooms(struct Room* r1, struct Room* r2) {
    if (r1 < r2) {
        sem_wait(&r1->mutex);
        sem_wait(&r2->mutex);
    } else {
        sem_wait(&r2->mutex);
        sem_wait(&r1->mutex);
    }
}

void unlock_rooms(struct Room* r1, struct Room* r2) {
    sem_post(&r1->mutex);
    sem_post(&r2->mutex);
}

void* hunter_thread(void* arg) {
    struct Hunter* hunter = (struct Hunter*)arg;
    
    while (!hunter->exited) {
        usleep(1000);
        
        // R-17: Update stats
        sem_wait(&hunter->room->mutex);
        bool ghost_present = (hunter->room->ghost != NULL);
        sem_post(&hunter->room->mutex);
        
        if (ghost_present) {
            hunter->boredom = 0;
            hunter->fear++;
        } else {
            hunter->boredom++;
        }
        
        // R-18: Van check
        if (hunter->room->is_exit) {
            stack_clear(&hunter->breadcrumbs);
            hunter->returning_to_van = false;
            
            // R-18.2: Check for victory
            sem_wait(&hunter->case_file->mutex);
            bool solved = hunter->case_file->solved;
            sem_post(&hunter->case_file->mutex);
            
            if (solved) {
                sem_wait(&hunter->room->mutex);
                room_remove_hunter(hunter->room, hunter);
                sem_post(&hunter->room->mutex);
                
                hunter->exit_reason = LR_EVIDENCE;
                log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, LR_EVIDENCE);
                hunter->exited = true;
                continue;
            }
            
            // R-18.3: Swap device
            const enum EvidenceType* all_evidence;
            int count = get_all_evidence_types(&all_evidence);
            enum EvidenceType old_device = hunter->device;
            hunter->device = all_evidence[rand_int_threadsafe(0, count)];
            log_swap(hunter->id, hunter->boredom, hunter->fear, old_device, hunter->device);
        }
        
        // R-19: Check boredom/fear
        if (hunter->boredom >= ENTITY_BOREDOM_MAX) {
            sem_wait(&hunter->room->mutex);
            room_remove_hunter(hunter->room, hunter);
            sem_post(&hunter->room->mutex);
            
            hunter->exit_reason = LR_BORED;
            log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, LR_BORED);
            hunter->exited = true;
            continue;
        }
        
        if (hunter->fear >= HUNTER_FEAR_MAX) {
            sem_wait(&hunter->room->mutex);
            room_remove_hunter(hunter->room, hunter);
            sem_post(&hunter->room->mutex);
            
            hunter->exit_reason = LR_AFRAID;
            log_exit(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, LR_AFRAID);
            hunter->exited = true;
            continue;
        }
        
        // R-20: Attempt to gather evidence
        sem_wait(&hunter->room->mutex);
        bool has_matching_evidence = evidence_check(hunter->room->evidence, hunter->device);
        if (has_matching_evidence) {
            evidence_clear(&hunter->room->evidence, hunter->device);
        }
        sem_post(&hunter->room->mutex);
        
        if (has_matching_evidence) {
            casefile_add_evidence(hunter->case_file, hunter->device);
            log_evidence(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device);
            
            if (!hunter->room->is_exit) {
                hunter->returning_to_van = true;
                log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, true);
            }
        } else {
            // Small chance to return to van
            if (rand_int_threadsafe(0, 10) == 0 && !hunter->room->is_exit) {
                hunter->returning_to_van = true;
                log_return_to_van(hunter->id, hunter->boredom, hunter->fear, hunter->room->name, hunter->device, true);
            }
        }
        
        // R-21: Movement
        struct Room* target_room = NULL;
        
        if (hunter->returning_to_van) {
            target_room = stack_pop(&hunter->breadcrumbs);
            if (target_room == NULL) {
                target_room = hunter->room; // Stay in current room
            }
        } else {
            // Random exploration
            sem_wait(&hunter->room->mutex);
            if (hunter->room->connection_count > 0) {
                int idx = rand_int_threadsafe(0, hunter->room->connection_count);
                target_room = hunter->room->connections[idx];
            }
            sem_post(&hunter->room->mutex);
        }
        
        if (target_room != NULL && target_room != hunter->room) {
            struct Room* from_room = hunter->room;
            
            lock_rooms(from_room, target_room);
            
            bool can_move = room_add_hunter(target_room, hunter);
            if (can_move) {
                room_remove_hunter(from_room, hunter);
                
                unlock_rooms(from_room, target_room);
                
                if (!hunter->returning_to_van) {
                    stack_push(&hunter->breadcrumbs, from_room);
                }
                
                log_move(hunter->id, hunter->boredom, hunter->fear, from_room->name, target_room->name, hunter->device);
                hunter->room = target_room;
                
                if (hunter->returning_to_van && target_room->is_exit) {
                    log_return_to_van(hunter->id, hunter->boredom, hunter->fear, target_room->name, hunter->device, false);
                }
            } else {
                unlock_rooms(from_room, target_room);
            }
        }
    }
    
    return NULL;
}

// ==================== GHOST FUNCTIONS ====================

void ghost_init(struct Ghost* ghost, struct House* house) {
    ghost->id = DEFAULT_GHOST_ID;
    
    const enum GhostType* all_ghosts;
    int count = get_all_ghost_types(&all_ghosts);
    ghost->type = all_ghosts[rand_int_threadsafe(0, count)];
    
    int room_idx = rand_int_threadsafe(0, house->room_count);
    ghost->room = &house->rooms[room_idx];
    
    sem_wait(&ghost->room->mutex);
    ghost->room->ghost = ghost;
    sem_post(&ghost->room->mutex);
    
    ghost->boredom = 0;
    ghost->exited = false;
    
    log_ghost_init(ghost->id, ghost->room->name, ghost->type);
}

void* ghost_thread(void* arg) {
    struct Ghost* ghost = (struct Ghost*)arg;
    
    while (!ghost->exited) {
        usleep(1000);
        
        // R-13: Stats check
        sem_wait(&ghost->room->mutex);
        bool hunters_present = (ghost->room->hunter_count > 0);
        sem_post(&ghost->room->mutex);
        
        if (hunters_present) {
            ghost->boredom = 0;
        } else {
            ghost->boredom++;
        }
        
        // R-14: Exit condition
        if (ghost->boredom >= ENTITY_BOREDOM_MAX) {
            sem_wait(&ghost->room->mutex);
            ghost->room->ghost = NULL;
            sem_post(&ghost->room->mutex);
            
            log_ghost_exit(ghost->id, ghost->boredom, ghost->room->name);
            ghost->exited = true;
            continue;
        }
        
        // R-15: Take action
        int action = rand_int_threadsafe(0, 3);
        
        if (action == 0) {
            // Idle
            log_ghost_idle(ghost->id, ghost->boredom, ghost->room->name);
        } else if (action == 1) {
            // Leave evidence
            const enum EvidenceType* all_evidence;
            int count = get_all_evidence_types(&all_evidence);
            
            for (int i = 0; i < count; i++) {
                if (evidence_check((EvidenceByte)ghost->type, all_evidence[i])) {
                    sem_wait(&ghost->room->mutex);
                    room_add_evidence(ghost->room, all_evidence[i]);
                    sem_post(&ghost->room->mutex);
                    
                    log_ghost_evidence(ghost->id, ghost->boredom, ghost->room->name, all_evidence[i]);
                    break;
                }
            }
        } else {
            // Move (if no hunters present)
            if (!hunters_present) {
                sem_wait(&ghost->room->mutex);
                if (ghost->room->connection_count > 0) {
                    int idx = rand_int_threadsafe(0, ghost->room->connection_count);
                    struct Room* target_room = ghost->room->connections[idx];
                    struct Room* from_room = ghost->room;
                    sem_post(&ghost->room->mutex);
                    
                    lock_rooms(from_room, target_room);
                    
                    from_room->ghost = NULL;
                    target_room->ghost = ghost;
                    
                    unlock_rooms(from_room, target_room);
                    
                    log_ghost_move(ghost->id, ghost->boredom, from_room->name, target_room->name);
                    ghost->room = target_room;
                } else {
                    sem_post(&ghost->room->mutex);
                }
            }
        }
    }
    
    return NULL;
}

// ==================== HOUSE FUNCTIONS ====================

void house_init(struct House* house) {
    house->room_count = 0;
    hunter_array_init(&house->hunter_array);
    casefile_init(&house->case_file);
}

void house_cleanup(struct House* house) {
    for (int i = 0; i < house->room_count; i++) {
        room_cleanup(&house->rooms[i]);
    }
    hunter_array_cleanup(&house->hunter_array);
    casefile_cleanup(&house->case_file);
}
