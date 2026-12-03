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



typedef struct {
    char name[MAX_CHARNAME];
    int graduated;
    int position;
    int energy;
    int credits;
} Player;

static Player *players;
static int player_nr;

//function prototypes
int isGraduated(void); //check if any player is graduated
void generatePlayers(int n, int initEnergy); //generate a new player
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
        if (takeLecture(player, smmObj_getName(node), smmObj_getNodeCredit(node)) == GRADE_COUNT)
            return 0;
        p->energy -= smmObj_getNodeEnergy(node);
        p->graduated = p->credits >= GRADUATE_CREDIT;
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
    case EXPERIMENT:
        p->energy -= smmObj_getNodeEnergy(node);
        break;
    }
    return 1;
}


void generatePlayers(int n, int initEnergy)
{
    players = calloc(n, sizeof *players);
    if (players == NULL)
        return;
    for (int i = 0; i < n; ++i) {
        snprintf(players[i].name, sizeof players[i].name, "Player %d", i + 1);
        players[i].energy = initEnergy;
    }
}

void goForward(int player, int steps)
{
    int boardSize = smmdb_len(LISTNO_NODE);
    Player *p = &players[player];
    for (int step = 0; step < steps; ++step) {
        p->position = (p->position + 1) % boardSize;
        void *node = smmdb_getData(LISTNO_NODE, p->position);
        if (smmObj_getNodeType(node) == HOME) {
            int bonus = smmObj_getNodeEnergy(node);
            p->energy += bonus;
            printf("Home: energy +%d\n", bonus);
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
        printf("%s: node %d, energy %d, credits %d\n",
               players[i].name, players[i].position, players[i].energy, players[i].credits);
}

static void cleanUp(void)
{
    free(players);
    for (int list = 0; list < LISTNO_OFFSET_GRADE + MAX_PLAYER; ++list) {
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
            || type < LECTURE || type > FESTIVAL
            || !storeObject(LISTNO_NODE, smmObj_genObject(BOARD_OBJECT, name, type, credit, energy, GRADE_COUNT))) {
            fprintf(stderr, "Error loading record %d\n", board_nr + 1);
            fclose(fp);
            return EXIT_FAILURE;
        }
        ++board_nr;
    }
    if (ferror(fp) || board_nr == 0) {
        fclose(fp);
        return EXIT_FAILURE;
    }
    fclose(fp);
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
    generatePlayers(player_nr, 100);
    if (players == NULL)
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
        goForward(player, die_result);

        //4-4. take action at the destination node of the board
        if (!actionNode(player))
            return EXIT_FAILURE;

        //4-5. next turn
        if (!players[player].graduated)
            player = (player + 1) % player_nr;
    }
    printf("%s graduated!\n", players[player].name);
    printGrades(player);
    return 0;
}
