#include "smm_common.h"
#include "smm_object.h"

typedef struct {
    ObjectKind kind;
    char name[MAX_CHARNAME];
    smmNode_e type;
    int credit;
    int energy;
    smmGrade_e grade;
} MarbleObject;

void *smmObj_genObject(ObjectKind kind, const char *name, smmNode_e type,
                       int credit, int energy, smmGrade_e grade)
{
    MarbleObject *object = malloc(sizeof *object);
    if (object != NULL) {
        object->kind = kind;
        snprintf(object->name, sizeof object->name, "%s", name);
        object->type = type;
        object->credit = credit;
        object->energy = energy;
        object->grade = grade;
    }
    return object;
}

const char *smmObj_getName(const void *object)
{
    const MarbleObject *item = object;
    return item->name;
}

smmNode_e smmObj_getNodeType(const void *object)
{
    const MarbleObject *item = object;
    return item->type;
}

int smmObj_getNodeCredit(const void *object)
{
    const MarbleObject *item = object;
    return item->credit;
}

int smmObj_getNodeEnergy(const void *object)
{
    const MarbleObject *item = object;
    return item->energy;
}

smmGrade_e smmObj_getGrade(const void *object)
{
    const MarbleObject *item = object;
    return item->grade;
}

const char *smmObj_getGradeName(smmGrade_e grade)
{
    static const char *names[] = {"A+", "A0", "A-", "B+", "B0", "B-", "C+", "C0", "C-"};
    return names[grade];
}

const char *smmObj_getTypeName(smmNode_e type)
{
    static const char *names[] = {"lecture", "restaurant", "lab", "home",
                                  "experiment", "food chance", "festival"};
    return names[type];
}
