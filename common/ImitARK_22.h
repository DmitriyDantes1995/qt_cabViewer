#ifndef ImitARK_22H
#define ImitARK_22H

#include "ModelCommonHeader.h"
//#include "..\\libs\\ICD\\ICD_ARK_22.h"
//#include "..\\libs\\libRaNET\\DevInfo.h"
//---------------------------------------------------------------------------


#pragma pack( push, 1 )
//---------------------------------------------------------------------------

#ifndef dRB_CallSign_MAXLen
#define dRB_CallSign_MAXLen              4// Максимальная длина позывного
#endif
//---------------------------------------------------------------------------

struct TImitARK_22 {
    TModelHeader ModelHeader;
    //TModuleDeviceState DevState;
    // Данные модели
    union {
        struct {
            //! Использовать входные данные напрямую из общей памяти, т.е. не обновлять их программно
            uint32_t DirectShmInput    :  1;
            uint32_t Settings_Reserve  : 31;
        };
        uint32_t DA_Settings;
    };
    struct COut {
        union {
            struct {
                uint32_t Freq_Valid         :  1;// Достоверность частоты настройки
                uint32_t Bearing_Valid      :  1;// Достоверность КУР АРК
                uint32_t Inner              :  1;// Признак "Ближний"
                uint32_t CS_Send            :  1;// Признак "Выдача позывного"
                uint32_t ControlTest        :  1;// Признак "Тестовый контроль"
                uint32_t Attributes_Reserve : 27;
            };
            uint32_t DA_Attributes;
        };
        double Freq;// (кГц) - частота настройки
        float Bearing;// (рад) - КУР АРК
        float Distance;// (м) - дальность до радиомаяка
        wchar_t CS[ dRB_CallSign_MAXLen + 1 ];// Позывной ("CS" ("Callsign") - сокращение ИКАО)
        float A318_DisplayFreq;// (кГц) - частота для отображения на индикаторе пульта предварительной настройки (ППН) каналов АРК A-318
        uint8_t NavDB_ReceiveCount;// Счётчик получений "Навигационной Базы Данных"
    } Out;
};
//---------------------------------------------------------------------------

#pragma pack(pop)
//---------------------------------------------------------------------------

#endif

