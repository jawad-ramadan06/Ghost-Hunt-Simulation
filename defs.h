
#ifndef DEFS_H
#define DEFS_H

#include <stdbool.h>
#include <semaphore.h>
#include <pthread.h>

/*
    You are free to rename all of the types and functions defined here.

    The ghost ID must remain the same for the validator to work correctly.
*/

#define MAX_ROOM_NAME 64
#define MAX_HUNTER_NAME 64
#define MAX_ROOMS 24
#define MAX_ROOM_OCCUPANCY 8
#define MAX_CONNECTIONS 8
#define ENTITY_BOREDOM_MAX 15
#define HUNTER_FEAR_MAX 15
#define DEFAULT_GHOST_ID 68057

typedef unsigned char EvidenceByte; // Just giving a helpful name to unsigned char for evidence bitmasks

enum LogReason {
    LR_EVIDENCE = 0,
    LR_BORED = 1,
    LR_AFRAID = 2
};

enum EvidenceType {
    EV_EMF          = 1 << 0,
    EV_ORBS         = 1 << 1,
    EV_RADIO        = 1 << 2,
    EV_TEMPERATURE  = 1 << 3,
    EV_FINGERPRINTS = 1 << 4,
    EV_WRITING      = 1 << 5,
    EV_INFRARED     = 1 << 6,
};

enum GhostType {
    GH_POLTERGEIST  = EV_FINGERPRINTS | EV_TEMPERATURE | EV_WRITING,
    GH_THE_MIMIC    = EV_FINGERPRINTS | EV_TEMPERATURE | EV_RADIO,
    GH_HANTU        = EV_FINGERPRINTS | EV_TEMPERATURE | EV_ORBS,
    GH_JINN         = EV_FINGERPRINTS | EV_TEMPERATURE | EV_EMF,
    GH_PHANTOM      = EV_FINGERPRINTS | EV_INFRARED    | EV_RADIO,
    GH_BANSHEE      = EV_FINGERPRINTS | EV_INFRARED    | EV_ORBS,
    GH_GORYO        = EV_FINGERPRINTS | EV_INFRARED    | EV_EMF,
    GH_BULLIES      = EV_FINGERPRINTS | EV_WRITING     | EV_RADIO,
    GH_MYLING       = EV_FINGERPRINTS | EV_WRITING     | EV_EMF,
    GH_OBAKE        = EV_FINGERPRINTS | EV_ORBS        | EV_EMF,
    GH_YUREI        = EV_TEMPERATURE  | EV_INFRARED    | EV_ORBS,
    GH_ONI          = EV_TEMPERATURE  | EV_INFRARED    | EV_EMF,
    GH_MOROI        = EV_TEMPERATURE  | EV_WRITING     | EV_RADIO,
    GH_REVENANT     = EV_TEMPERATURE  | EV_WRITING     | EV_ORBS,
    GH_SHADE        = EV_TEMPERATURE  | EV_WRITING     | EV_EMF,
    GH_ONRYO        = EV_TEMPERATURE  | EV_RADIO       | EV_ORBS,
    GH_THE_TWINS    = EV_TEMPERATURE  | EV_RADIO       | EV_EMF,
    GH_DEOGEN       = EV_INFRARED     | EV_WRITING     | EV_RADIO,
    GH_THAYE        = EV_INFRARED     | EV_WRITING     | EV_ORBS,
    GH_YOKAI        = EV_INFRARED     | EV_RADIO       | EV_ORBS,
    GH_WRAITH       = EV_INFRARED     | EV_RADIO       | EV_EMF,
    GH_RAIJU        = EV_INFRARED     | EV_ORBS        | EV_EMF,
    GH_MARE         = EV_WRITING      | EV_RADIO       | EV_ORBS,
    GH_SPIRIT       = EV_WRITING      | EV_RADIO       | EV_EMF,
};

struct CaseFile {
    EvidenceByte collected; // Union of all of the evidence bits collected between all hunters
    bool         solved;    // True when >=3 unique bits set
    sem_t        mutex;     // Used for synchronizing both fields when multithreading
};

// Implement here based on the requirements, should all be allocated to the House structure

// Forward declarations
struct Room;
struct Ghost;
struct Hunter;

// Room stack node for breadcrumb trail
typedef struct RoomNode {
    struct Room* room;
    struct RoomNode* next;
} RoomNode;

typedef struct RoomStack {
    RoomNode* head;
} RoomStack;


struct Room {
	char name[MAX_ROOM_NAME];
    struct Room* connections[MAX_CONNECTIONS];
    int connection_count;
    struct Ghost* ghost;
    struct Hunter* hunters[MAX_ROOM_OCCUPANCY];
    int hunter_count;
    bool is_exit;
    EvidenceByte evidence;
    sem_t mutex;

};

// Implement here based on the requirements, should be allocated to the House structure
struct Ghost {
	int id;
    enum GhostType type;
    struct Room* room;
    int boredom;
    bool exited;

};


struct Hunter {
    char name[MAX_HUNTER_NAME];
    int id;
    struct Room* room;
    struct CaseFile* case_file;
    enum EvidenceType device;
    RoomStack breadcrumbs;
    int fear;
    int boredom;
    enum LogReason exit_reason;
    bool exited;
    bool returning_to_van;
};


typedef struct HunterArray {
    struct Hunter** hunters;
    int size;
    int capacity;
} HunterArray;

// Can be either stack or heap allocated
struct House {
	struct Room rooms[MAX_ROOMS];
	int room_count;
    struct Room* starting_room; // Needed by house_populate_rooms, but can be adjusted to suit your needs.
    HunterArray hunter_array;
    struct CaseFile case_file;
    struct Ghost ghost;
};

/* The provided `house_populate_rooms()` function requires the following functions.
   You are free to rename them and change their parameters and modify house_populate_rooms()
   as needed as long as the house has the correct rooms and connections after calling it.
*/

// room fns 

void room_init(struct Room* room, const char* name, bool is_exit);
void room_connect(struct Room* a, struct Room* b); // Bidirectional connection
bool room_add_hunter(struct Room* room, struct Hunter* hunter);
void room_remove_hunter(struct Room* room, struct Hunter* hunter);
void room_add_evidence(struct Room* room, enum EvidenceType evidence);
void room_cleanup(struct Room* room);


// Room stack fns
void stack_init(RoomStack* stack);
void stack_push(RoomStack* stack, struct Room* room);
struct Room* stack_pop(RoomStack* stack);
void stack_clear(RoomStack* stack);

// Evidence fns
bool evidence_check(EvidenceByte evidence, enum EvidenceType type);
void evidence_set(EvidenceByte* evidence, enum EvidenceType type);
void evidence_clear(EvidenceByte* evidence, enum EvidenceType type);
int evidence_count_bits(EvidenceByte evidence);

// Case file fns
void casefile_init(struct CaseFile* cf);
void casefile_add_evidence(struct CaseFile* cf, enum EvidenceType evidence);
void casefile_cleanup(struct CaseFile* cf);

// Hunter fns
void hunter_init(struct Hunter* hunter, const char* name, int id, struct Room* start_room, struct CaseFile* cf);
void* hunter_thread(void* arg);
void hunter_cleanup(struct Hunter* hunter);

// Hunter array fns
void hunter_array_init(HunterArray* arr);
void hunter_array_append(HunterArray* arr, struct Hunter* hunter);
void hunter_array_cleanup(HunterArray* arr);

// Ghost fns
void ghost_init(struct Ghost* ghost, struct House* house);
void* ghost_thread(void* arg);

// House fns
void house_init(struct House* house);
void house_cleanup(struct House* house);

#endif // DEFS_H
