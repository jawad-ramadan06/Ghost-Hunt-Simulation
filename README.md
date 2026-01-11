# Ghost Hunt Simulation

A multithreaded C simulation of ghost hunters exploring a haunted house, based on Phasmophobia.

## Project Structure

```
defs.h              - Complete structure definitions and function declarations
implementation.c    - All core functionality (evidence, rooms, hunters, ghost)
main.c              - Main control flow and user interface
helpers.c           - Provided helper functions (logging, utilities)
helpers.h           - Provided helper function declarations
Makefile            - Build configuration
validate_logs.py    - Python script for validating simulation logs
```

## How to Build

To compile the project:

```bash
make
```

To clean build artifacts:

```bash
make clean
```

## How to Run

Execute the program:

```bash
./ghostHunt
```

The program will prompt you to enter hunter names and IDs. Type "done" when finished adding hunters.

### Example

```
Enter hunter name (or 'done' to finish): Alice
Enter hunter ID: 1
Hunter 'Alice' (ID: 1) added!

Enter hunter name (or 'done' to finish): Bob
Enter hunter ID: 2
Hunter 'Bob' (ID: 2) added!

Enter hunter name (or 'done' to finish): done
```

## How It Works

### Overview

- Hunters explore rooms searching for evidence using their devices
- Ghost wanders the house leaving evidence clues
- Goal: Find 3 unique pieces of evidence to identify the ghost type

### Key Features

#### 1. Evidence System (Bitwise Operations)
- 7 types of evidence as bit flags
- Each ghost type has 3 unique evidence types
- Evidence collected in a shared CaseFile

#### 2. Room Navigation
- 13 rooms in Willow House layout
- Hunters use breadcrumb stack to return to van
- Maximum occupancy enforced per room

#### 3. Multithreading
- One thread per hunter + one ghost thread
- Semaphore-based synchronization prevents race conditions
- Deadlock Prevention: Rooms locked in consistent memory address order

#### 4. Hunter Behavior
- Start in van with random device
- Explore rooms, collect matching evidence
- Return to van to swap devices
- Exit if: too scared (fear >= 15), too bored (boredom >= 15), or case solved

#### 5. Ghost Behavior
- Starts in random room with random type
- Leaves evidence clues in rooms
- Moves between rooms (unless hunters present)
- Exits when bored (no hunter contact for 15 turns)

### Statistics Tracking

- **Fear**: Increases when hunter in same room as ghost
- **Boredom**: Increases when alone (resets when with ghost/hunters)

## Testing

### Check for Memory Leaks

```bash
valgrind ./ghostHunt
```

OR

```bash
valgrind --leak-check=full ./ghostHunt
```

### Validate Logs

```bash
python3 validate_logs.py
```

## Game Mechanics

### Evidence Types (7 total)

- EMF
- Orbs
- Radio
- Temperature
- Fingerprints
- Writing
- Infrared

### Ghost Types (24 total)

Each ghost has exactly 3 unique evidence types.

**Examples:**
- **Poltergeist**: prints, temp, writing
- **Jinn**: prints, temp, emf
- **Phantom**: prints, infrared, radio
- **Banshee**: prints, infrared, orbs

### Winning Condition

Hunters must collect 3 unique pieces of evidence. Once collected, they return to the van and exit with reason "evidence".

**Example:**
```
Evidence Collected: emf, temp, prints
Evidence Count: 3/3
Status: SOLVED!
Identified Ghost Type: jinn
```

### Losing Conditions

Hunters exit if:
- Fear reaches 15 (too scared)
- Boredom reaches 15 (no ghost contact)
- Ghost exits from boredom (simulation ends)