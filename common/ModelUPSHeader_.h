#ifndef ModelUPSHeaderH
#define ModelUPSHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

typedef struct
{
	unsigned long Bat_Cap;      // Текущий заряд батарей, % // +0
	unsigned long Bat_Temp;     // Текущая температура батарей, С // +4
	unsigned long Bat_RunTime;  // Время работы от батарей, минуты // +8
	unsigned long Bat_BadNum;   // Кол-во неисправных батарей // +12

	unsigned long MaxInVolt;    // Макс. входное напряжение за время работы монитора // +16
	unsigned long MinInVolt;    // Мин.  входное напряжение за время работы монитора // +20
	unsigned long CurInVolt;    // Тек.  входное напряжение // +24

	unsigned long MaxInFreq;    // Макс. входная частота за время работы монитора // +28
	unsigned long MinInFreq;    // Мин.  входная частота за время работы монитора // +32
	unsigned long CurInFreq;    // Тек.  входная частота // +36

	unsigned long CurOutVolt;   // Тек. выходное напряжение // +40
	unsigned long CurOutAmp;    // Тек. выходной ток // +44
	unsigned long CurOutLoad;   // Тек. нагрузка // +48
	unsigned long CurOutFreq;   // Тек. выходная частота // +52

	unsigned long Diagnostic;   // 32 флага состояния // +56
	unsigned long Abnormals;    // флаги отказов // +60

	bool Comm;                  // Статус связи с ИБП // +64
} _UPS_Info; // sizeof(_UPS_Info) = 65 //

struct TModelUPS{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  _UPS_Info UPS_1;   // Структура параметров ИБП №1 // +62
  _UPS_Info UPS_2;   // Структура параметров ИБП №2 // +62 +65
  _UPS_Info UPS_3;   // Структура параметров ИБП №3 // 

  unsigned short Status; // 0 = OK, 1 = ПРЕДУПРЕЖДЕНИЕ, 2 = ТРЕВОГА // +62 +65 +65
  bool UPS_Show;		 // 1 = Форма видна, 0 = Не видна //
  bool ShutDownInit;	 // 1 = ShutDown Initiated //  
};
#pragma pack(pop)
#endif
