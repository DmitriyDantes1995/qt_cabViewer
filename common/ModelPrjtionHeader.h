/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelPrjtionHeader.h                                              |
| Copyright (c) Russian Avionics, 2006                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************/

#ifndef ModelPrjtionHeaderH
#define ModelPrjtionHeaderH

#include "ModelCommonHeader.h"

#define	MPRJ_MAX_PRJ    31  // максимальное количество проекторов + 1(последний только суммарные параметры,
                            // например, чтобы посмотреть, что все проекторы выключены и лампы остыли, надо посмотреть
                            // что Prjtion[MPRJ_MAX_PRJ-1].PowerSum == 0, а только первый Prjtion[0].PowerSum == 0)

#pragma pack(push,1) //¬ыравнивание полей структур должно быть на 1 байт
struct TPrjtion // 96 байта
{
    char Name[32];              // ( 0) им€ проектора
    int  PowerSum;              // (32) дл€ индекса [MP_MAX_PRJ-1](суммарные параметры дл€ всех) = 0(все выключены, можно отключать)
    char PowerState[28];        // (36) состо€ние питани€ устройства (строка)
    int  TotalTime;             // (64) общее врем€ наработки устройства (если есть)
    int  LampTRem;              // (68) врем€ работы лампы 1 оставшеес€ (если есть)
    int  LampTRem2;             // (72) врем€ работы лампы 2 оставшеес€ (если есть)
    int  TypeID;                // (76) тип проектора
    int  Reserve[4];
};

struct TModelPrjtion {//ќбласть данных модели. –азмер области данных модели не может превышать MaxModelDataSize (ModelCommonHeader.h)
    TModelHeader ModelHeader; //ќб€зательный заголовок
    //ƒанные модели
    struct {
        WORD countPrj; // (62)
        TPrjtion Prjtion[MPRJ_MAX_PRJ]; // (64) данные по проекторам 0..countPrj-1, MPRJ_MAX_PRJ-1(суммарные параметры)
        //признаки дл€ доп. диагностики // (3040)
        union {
            struct {
                unsigned FormAlreadyShow : 1; // форма управлени€ проекторами уже показана
                unsigned Errors          : 1; // (не используетс€!) ≈сть дополнительные ошибки, см. форму управлени€ проекторами
                unsigned ErrorZZZ        : 1; // (не используетс€!) нет доступа к функции библиотеки
                unsigned proektorILS     : 1; // (не используетс€!) ƒоступность проектора ILS
                unsigned Night           : 1; // (не используетс€!) ночной режим
                unsigned Shutter         : 1; // (не используетс€!) шторка
                unsigned Info            : 1; // (не используетс€!) отладочна€ информаци€
            };
            unsigned forStatSize;
        } prizn;
    } Out;
};
#pragma pack(pop)

#endif
