//
//  main.c
//  SMMarble
//
//  Created by Juyeop Kim on 2023/11/05.
//

#include <time.h>
#include <string.h>
#include "smm_object.h"
#include "smm_database.h"
#include "smm_common.h"

#define BOARDFILEPATH "marbleBoardConfig.txt"
#define FOODFILEPATH "marbleFoodConfig.txt"
#define FESTFILEPATH "marbleFestivalConfig.txt"


//board configuration parameters
static int board_nr;
static int food_nr;
static int festival_nr;
static int lab_position = -1;



typedef struct {
    char name[MAX_CHARNAME];
    int graduated;
    int position;
    int energy;
    int credits;
    int experiment_target; /* 0 when not doing an experiment */
} Player;

static Player *players;
static int player_nr;

//function prototypes
int isGraduated(void); //check if any player is graduated
int generatePlayers(int n, int initEnergy); //generate a new player
void printGrades(int player); //print grade history of the player
void goForward(int player, int step); //make player go "step" steps on the board (check if player is graduated)
void printPlayerStatus(void); //print all player status at the beginning of each turn
float calcAverageGrade(int player); //calculate average grade of the player
smmGrade_e takeLecture(int player, const char *lectureName, int credit); //take the lecture (insert a grade of the player)
void* findGrade(int player, const char *lectureName); //find the grade from the player's grade history






static int storeObject(int list, void *object)
{
    if (object == NULL || smmdb_addTail(list, object) != 0) {
        free(object);
        return 0;
    }
    return 1;
}


int rolldie(int player)
{
    char line[128];
    for (;;) {
        printf("%s | Enter to roll, g for grades: ", players[player].name);
        if (!fgets(line, sizeof line, stdin))
            return 0;
        if (line[0] != 'g' && line[0] != 'G')
            return rand() % MAX_DIE + 1;
        printGrades(player);
    }
}

void *findGrade(int player, const char *lectureName)
{
    int list = LISTNO_OFFSET_GRADE + player;
    for (int i = 0; i < smmdb_len(list); ++i) {
        void *record = smmdb_getData(list, i);
        if (strcmp(smmObj_getName(record), lectureName) == 0)
            return record;
    }
    return NULL;
}

float calcAverageGrade(int player)
{
    static const float points[] = {4.3f, 4.0f, 3.7f, 3.3f, 3.0f, 2.7f, 2.3f, 2.0f, 1.7f};
    float total = 0;
    int list = LISTNO_OFFSET_GRADE + player;
    for (int i = 0; i < smmdb_len(list); ++i) {
        void *record = smmdb_getData(list, i);
        total += smmObj_getNodeCredit(record) * points[smmObj_getGrade(record)];
    }
    return players[player].credits ? total / players[player].credits : 0;
}

void printGrades(int player)
{
    const int list = LISTNO_OFFSET_GRADE + player;
    printf("%s grades\n", players[player].name);
    for (int i = 0; i < smmdb_len(list); ++i) {
        void *record = smmdb_getData(list, i);
        smmGrade_e grade = smmObj_getGrade(record);
        int credit = smmObj_getNodeCredit(record);
        printf("  %s | %d credits | %s\n", smmObj_getName(record), credit, smmObj_getGradeName(grade));
    }
    if (players[player].credits)
        printf("  GPA: %.2f\n", calcAverageGrade(player));
    else
        puts("  No grades yet.");
}


smmGrade_e takeLecture(int player, const char *lectureName, int credit)
{
    smmGrade_e grade = rand() % GRADE_COUNT;
    void *record = smmObj_genObject(GRADE_OBJECT, lectureName, LECTURE, credit, 0, grade);
    if (!storeObject(LISTNO_OFFSET_GRADE + player, record))
        return GRADE_COUNT;
    players[player].credits += credit;
    printf("Earned %d credits, grade %s\n", credit, smmObj_getGradeName(grade));
    return grade;
}

//action code when a player stays at a node
static int actionNode(int player)
{
    Player *p = &players[player];
    void *node = smmdb_getData(LISTNO_NODE, p->position);
    smmNode_e type = smmObj_getNodeType(node);
    printf("Landed on %s (%s)\n", smmObj_getName(node), smmObj_getTypeName(type));
    switch (type) {
    case LECTURE:
        if (findGrade(player, smmObj_getName(node))) {
            puts("Already completed.");
            break;
        }
        if (p->energy < smmObj_getNodeEnergy(node)) {
            puts("Not enough energy to take this lecture.");
            break;
        }
        char choice[64];
        for (;;) {
            printf("Take this lecture (%d credits, energy cost %d)? [y/n]: ",
                   smmObj_getNodeCredit(node), smmObj_getNodeEnergy(node));
            if (!fgets(choice, sizeof choice, stdin))
                return 0;
            if (choice[0] == 'n' || choice[0] == 'N') {
                puts("Lecture dropped.");
                return 1;
            }
            if (choice[0] == 'y' || choice[0] == 'Y')
                break;
        }
        if (takeLecture(player, smmObj_getName(node), smmObj_getNodeCredit(node)) == GRADE_COUNT)
            return 0;
        p->energy -= smmObj_getNodeEnergy(node);
        break;
    case FOOD_CHANCE:
    case FESTIVAL: {
        int list = type == FOOD_CHANCE ? LISTNO_FOODCARD : LISTNO_FESTCARD;
        void *card = smmdb_getData(list, rand() % smmdb_len(list));
        puts(smmObj_getName(card));
        p->energy += smmObj_getNodeEnergy(card);
        break;
    }
    case RESTAURANT:
        p->energy += smmObj_getNodeEnergy(node);
        break;
    case HOME:
        break; /* goForward already applied the home bonus. */
    case LAB:
        break; /* Ordinary landing, no experiment in progress. */
    case EXPERIMENT:
        p->position = lab_position;
        p->experiment_target = rand() % MAX_DIE + 1;
        printf("Moved to %s. Experiment target: %d or higher.\n",
               smmObj_getName(smmdb_getData(LISTNO_NODE, lab_position)), p->experiment_target);
        break;
    }
    return 1;
}


int generatePlayers(int n, int initEnergy)
{
    players = calloc(n, sizeof *players);
    if (players == NULL)
        return 0;
    for (int i = 0; i < n; ++i) {
        char line[512];
        do {
            printf("Player %d name: ", i + 1);
            if (!fgets(line, sizeof line, stdin))
                return 0;
            line[strcspn(line, "\r\n")] = '\0';
            if (strlen(line) < sizeof players[i].name && line[strspn(line, " \t")])
                strcpy(players[i].name, line);
            else
                puts("Enter a nonempty name shorter than 200 bytes.");
        } while (!players[i].name[0]);
        players[i].energy = initEnergy;
    }
    return 1;
}

void goForward(int player, int steps)
{
    int boardSize = smmdb_len(LISTNO_NODE);
    Player *p = &players[player];
    for (int step = 0; step < steps; ++step) {
        p->position = (p->position + 1) % boardSize;
        void *node = smmdb_getData(LISTNO_NODE, p->position);
        printf(" -> %s\n", smmObj_getName(node));
        if (smmObj_getNodeType(node) == HOME) {
            int bonus = smmObj_getNodeEnergy(node);
            p->energy += bonus;
            printf("Home: energy +%d\n", bonus);
            if (p->credits >= GRADUATE_CREDIT) {
                p->graduated = 1;
                return;
            }
        }
    }
}

int isGraduated(void)
{
    for (int i = 0; i < player_nr; ++i)
        if (players[i].graduated)
            return 1;
    return 0;
}

void printPlayerStatus(void)
{
    for (int i = 0; i < player_nr; ++i)
        printf("%s: %s, experiment %s, credits %d, energy %d\n", players[i].name,
               smmObj_getName(smmdb_getData(LISTNO_NODE, players[i].position)),
               players[i].experiment_target ? "active" : "off", players[i].credits, players[i].energy);
}

static void cleanUp(void)
{
    free(players);
    for (int list = 0; list < LISTNO_OFFSET_GRADE + MAX_PLAYER; ++list) {
        /* Keep the database cursor at the head while removing tails. */
        if (smmdb_len(list) > 0)
            smmdb_getData(list, 0);
        while (smmdb_len(list) > 0)
            smmdb_deleteData(list, smmdb_len(list) - 1);
    }
}

int main(void) {
    
    FILE* fp;
    char name[MAX_CHARNAME];
    int type;
    int credit;
    int energy;
    
    char line[512], extra;
    int player = 0;
    int needs_lab = 0;
    if (atexit(cleanUp) != 0)
        return EXIT_FAILURE;

    board_nr = 0;
    food_nr = 0;
    festival_nr = 0;
    
    srand(time(NULL));
    
    
    //1. import parameters ---------------------------------------------------------------------------------
    //1-1. boardConfig 
    if ((fp = fopen(BOARDFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", BOARDFILEPATH);
        return -1;
    }
    
    printf("Reading board component......\n");
    while (fgets(line, sizeof line, fp)) //read a node parameter set
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (strspn(line, " \t") == strlen(line))
            continue;
        if (sscanf(line, "%199s %d %d %d %c", name, &type, &credit, &energy, &extra) != 4
            || (board_nr == 0 && type != HOME)
            || type < LECTURE || type > FESTIVAL
            || !storeObject(LISTNO_NODE, smmObj_genObject(BOARD_OBJECT, name, type, credit, energy, GRADE_COUNT))) {
            fprintf(stderr, "Error loading record %d\n", board_nr + 1);
            fclose(fp);
            return EXIT_FAILURE;
        }
        if (type == LAB && lab_position < 0)
            lab_position = board_nr;
        if (type == EXPERIMENT)
            needs_lab = 1;
        ++board_nr;
    }
    if (ferror(fp) || board_nr == 0) {
        fclose(fp);
        return EXIT_FAILURE;
    }
    fclose(fp);
    if (needs_lab && lab_position < 0) {
        fprintf(stderr, "An experiment square requires a laboratory on the board.\n");
        return EXIT_FAILURE;
    }
    printf("Total number of board nodes : %i\n", board_nr);
    
    
    
    //2. food card config 
    if ((fp = fopen(FOODFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", FOODFILEPATH);
        return -1;
    }
    
    printf("\n\nReading food card component......\n");
    while (fgets(line, sizeof line, fp)) //read a food parameter set
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (strspn(line, " \t") == strlen(line))
            continue;
        if (sscanf(line, "%199s %d %c", name, &energy, &extra) != 2
            || !storeObject(LISTNO_FOODCARD, smmObj_genObject(FOOD_OBJECT, name, HOME, 0, energy, GRADE_COUNT))) {
            fprintf(stderr, "Error loading record %d\n", food_nr + 1);
            fclose(fp);
            return EXIT_FAILURE;
        }
        ++food_nr;
    }
    if (ferror(fp) || food_nr == 0) {
        fclose(fp);
        return EXIT_FAILURE;
    }
    fclose(fp);
    printf("Total number of food cards : %i\n", food_nr);
    
    
    
    //3. festival card config 
    if ((fp = fopen(FESTFILEPATH,"r")) == NULL)
    {
        printf("[ERROR] failed to open %s. This file should be in the same directory of SMMarble.exe.\n", FESTFILEPATH);
        return -1;
    }
    
    printf("\n\nReading festival card component......\n");
    while (fgets(line, sizeof line, fp)) //read a festival card string
    {
        line[strcspn(line, "\r\n")] = '\0';
        if (strspn(line, " \t") == strlen(line))
            continue;
        if (strlen(line) >= MAX_CHARNAME
            || !storeObject(LISTNO_FESTCARD, smmObj_genObject(FESTIVAL_OBJECT, line, HOME, 0, 0, GRADE_COUNT))) {
            fprintf(stderr, "Error loading record %d\n", festival_nr + 1);
            fclose(fp);
            return EXIT_FAILURE;
        }
        ++festival_nr;
    }
    if (ferror(fp) || festival_nr == 0) {
        fclose(fp);
        return EXIT_FAILURE;
    }
    fclose(fp);
    printf("Total number of festival cards : %i\n", festival_nr);
    
    
    
    //2. Player configuration ---------------------------------------------------------------------------------
    do
    {
        printf("Players (1-%d): ", MAX_PLAYER);
        if (!fgets(line, sizeof line, stdin))
            return 0;
        char *end;
        long count = strtol(line, &end, 10);
        end += strspn(end, " \t\r\n");
        if (*end == '\0' && count >= 1 && count <= MAX_PLAYER)
            player_nr = (int)count;
    }
    while (player_nr == 0);
    if (!generatePlayers(player_nr, smmObj_getNodeEnergy(smmdb_getData(LISTNO_NODE, 0))))
        return EXIT_FAILURE;

    //3. SM Marble game starts ---------------------------------------------------------------------------------
    while (!isGraduated())
    {
        //4-1. initial printing
        printPlayerStatus();

        //4-2. die rolling
        int die_result = rolldie(player);
        if (die_result == 0)
            return 0;
        printf("Rolled %d\n", die_result);

        //4-3. go forward
        if (players[player].experiment_target) {
            Player *p = &players[player];
            void *lab = smmdb_getData(LISTNO_NODE, p->position);
            p->energy -= smmObj_getNodeEnergy(lab);
            if (die_result >= p->experiment_target) {
                p->experiment_target = 0;
                puts("Experiment complete. Move on your next turn.");
            } else {
                puts("Experiment failed. Stay in the lab.");
            }
        } else {
            goForward(player, die_result);

            //4-4. take action at the destination node of the board
            if (!players[player].graduated && !actionNode(player))
                return EXIT_FAILURE;
        }

        //4-5. next turn
        if (!players[player].graduated)
            player = (player + 1) % player_nr;
    }
    printf("%s graduated!\n", players[player].name);
    printGrades(player);
    return 0;
}
