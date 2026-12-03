#ifndef SMM_OBJECT_H
#define SMM_OBJECT_H

typedef enum { LECTURE, RESTAURANT, LAB, HOME, EXPERIMENT, FOOD_CHANCE, FESTIVAL } smmNode_e;
typedef enum { A_PLUS, A_ZERO, A_MINUS, B_PLUS, B_ZERO, B_MINUS,
               C_PLUS, C_ZERO, C_MINUS, GRADE_COUNT } smmGrade_e;
typedef enum { BOARD_OBJECT, FOOD_OBJECT, FESTIVAL_OBJECT, GRADE_OBJECT } ObjectKind;

void *smmObj_genObject(ObjectKind kind, const char *name, smmNode_e type,
                       int credit, int energy, smmGrade_e grade);
const char *smmObj_getName(const void *object);
smmNode_e smmObj_getNodeType(const void *object);
int smmObj_getNodeCredit(const void *object);
int smmObj_getNodeEnergy(const void *object);
smmGrade_e smmObj_getGrade(const void *object);
const char *smmObj_getGradeName(smmGrade_e grade);
const char *smmObj_getTypeName(smmNode_e type);

#endif
