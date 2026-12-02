#ifndef ImitVND_94H
#define ImitVND_94H

#include "ModelCommonHeader.h"
#include "..\\libs\\ICD\\ICD_VND_94.h"
//#include "..\\libs\\libRaNET\\DevInfo.h"
//---------------------------------------------------------------------------


#pragma pack( push, 1 )
//---------------------------------------------------------------------------

struct TImitVND_94 {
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
                uint32_t DME_Mode           :  1;// Режим "DME"
                uint32_t ILS_Mode           :  1;// Режим навигации - "ILS" (режима "Посадка")
                uint32_t Freq_Valid         :  1;// Достоверность частоты настройки
                uint32_t Distance_Valid     :  1;// Достоверность дальности до радиомаяка
                uint32_t ControlTest        :  1;// Признак "Тестовый контроль"
                uint32_t Attributes_Reserve : 27;
            };
            uint32_t DA_Attributes;
        };
        double Freq;// (МГц) - частота настройки
        float Azimuth;// (рад) - азимут на радиомаяк в режиме "Навигация"
        float Distance;// (м) - дальность до радиомаяка
        uint8_t NavDB_ReceiveCount;// Счётчик получений "Навигационной Базы Данных"
    } Out;
    // Обмен: БПК
    ICD_VND_94 ICD;
};
//---------------------------------------------------------------------------

#pragma pack( pop )
//---------------------------------------------------------------------------

#endif

