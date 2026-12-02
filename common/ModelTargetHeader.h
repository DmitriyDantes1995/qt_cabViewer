//------------------------------------------------------------------------------
// Project  : Aircraft training simulator
// Software : Equipment models service RaNET
// File Name: ModelTargetsHeader.h
// Copyright (c) Russian Avionics, 2006
// ALL RIGHTS RESERVED
//------------------------------------------------------------------------------
// Модель в главном цикле генерирует событие "ModelTargetsEvent"
// Чтобы открыть можно использовать OpenEvent(EVENT_ALL_ACCESS,TRUE,"ModelTargetsEvent");
//------------------------------------------------------------------------------

#ifndef ModelTargetHeaderH
#define ModelTargetHeaderH

#include "ModelCommonHeader.h"
#include "TargetsConfig.h"

// Для целей
#define dTargetsMaxCount                               30  // Максимальное количество целей
#define dAirTargetsMaxCount      ( dTargetsMaxCount / 2 )  // Максимальное количество воздушных целей
#define dSeaGndTargetsMaxCount   ( dTargetsMaxCount / 2 )  // Максимальное количество морских и наземных целей
#define dTargetVRML_Index                               1  // Индекс цели "ВРМЛ" ("Вспомогательное рабочее место лётчика") в массиве целей
#define dTargetWeaponMaxCount                          12  // Максимальное количество точек подвески оружия у цели
#define dTargetLockedAimMaxCount                       10  // Максимальное количество целей на сопровождении у цели
// Признаки госопознавания:
#define dStateIdent_Hostile               0x00  // Признак госопознавания "Чужой";
#define dStateIdent_Friendly              0x01  // Признак госопознавания "Свой";
#define dStateIdent_NotIdenti             0x02  // Признак госопознавания "Неопознанная";
#define dStateIdent_BadIdenti             0x03  // Признак госопознавания "Неуверенно опознанная";
// Помехопостановщик (типы помех):
#define dJammer_TypeNone                  0x00  // Помехи Нет;
#define dJammer_Type1                     0x01  // Помеха "Тип 1";
#define dJammer_Type2                     0x02  // Помеха "Тип 2";
#define dJammer_ShPN                      0x04  // Помеха "ШПН" ("шумовая непрерывная");
#define dJammer_ShPP                      0x08  // Помеха "ШПП" ("шумовая прерывистая");
#define dJammer_PP                        0x10  // Помеха "ПП" ("пассивная");
// Состояние цели
#define dTargetsState_Absence             0x00  // Признак "Отсутствие цели"
#define dTargetsState_Availability        0x01  // Признак "Наличие цели"
#define dTargetsState_Remote              0x02  // Признак "Удаленная цель" (ВРМЛ, РМЛ другого тренажера)
// Состояние движения
#define dTargetsMoveState_Stop            0x00  // Цель остановлена
#define dTargetsMoveState_Start           0x01  // Цель запущена с начала маршрута
#define dTargetsMoveState_Continue        0x02  // Цель продолжает движение с текущего положения
#define dTargetsMoveState_Crush           0x03  // Цель подбита
// Состояние цели от визуализации
#define dTargetsVisualState_Crush         0x04  // Цель подбита
#define dTargetsVisualState_Hit           0x08  // Попадание в цель (но еще не сбили)
// Режим работы БРЛС
#define dTargetRLModeOff			0 // БРЛС выключена
#define dTargetRLModeReview			1 // БРЛС в режиме обзор
#define dTargetRLModeLockonSNP		2 // БРЛС в режиме сопровождения на проходе
#define dTargetRLModeLockonRNP		3 // БРЛС в режиме непрерывной пеленгации
#define dTargetRLModeLP				4 // цель в зоне пуска
// Тип оборудования Tacan
#define dTacanTypeTacan             1 // Обычное оборудование Tacan (выдает только дальность)
#define dTacanTypeAirTacan          2 // Оборудование Air Tacan (выдает дальность и азимут)

#pragma pack(push,1)
//------------------------------------------------------------------------------
struct CTarget
{ // Структура "Цель" (объект структуры - объект любого типа цели)
	int          CNT;                              // "Контрольная сумма"
	unsigned int unType;                           // Тип цели
	double       dblLatitude, dblLongitude;        // Широта, долгота цели (радианы)
	float        fltAltitude;                      // Высота цели эталонная (м)
	float        fltVelocity;                      // Скорость истинная цели (м/с)
	float        fltPsi, fltTet, fltGam;           // Курс, тангаж, крен цели (радианы)
	union
	{
		struct
		{   // unDataAlignment[0]
			// Параметры цели
			unsigned int unTargetState       :  8; // Состояние объекта
			unsigned int unMoveState         :  8; // Состояние движения объекта
			unsigned int unStateIdent        :  6; // Госопознавание
			unsigned int unJammer            :  8; // Помехопостановщик
			unsigned int unLaserDesignation  :  2; // Признак "Лазерный подсвет цели"
			// unDataAlignment[1]
			// Параметры механизации объекта
			unsigned int N_gear              :  3; // "1" - носовая стойка шасси выпущена;
			unsigned int L_gear              :  3; // "1" - левая   стойка шасси выпущена;
			unsigned int R_gear              :  3; // "1" - правая  стойка шасси выпущена;
			unsigned int Flaps               :  3; // "1" - закрылки выпущены;
			unsigned int LW_edges            :  3; // "1" - носки крыла выпущены;
			unsigned int AirBreake           :  3; // "1" - тормозные щитки выпущены;
			// Светотехнические параметры механизации объекта
			unsigned int BANO                :  3; // "1" - навигационные огни включены, "0" - выключены;
			unsigned int LandLight           :  3; // "1" - посадочная фара включена, "0" - выключена;
			unsigned int TaxiLight           :  3; // "1" - рулежная фара включена, "0" - выключена;
			unsigned int unReserve1          :  5; // резерв
			// unDataAlignment[2]
			unsigned int BANO_Prcnt          :  8; // интенсивность навигационных огней (%)
			// Параметры оборудования
			unsigned int RL_Tx               :  1; // "1" - излучение БРЛС
			unsigned int RL_Mode             :  4; // Режим работы БРЛС/ОЛС
			unsigned int RL_PPS              :  1; // ППС
			unsigned int unReserve2          :  2; // резерв
			unsigned int Ammo                :  1; // Наличие боекомплекта
			// Параметры оборудования Tacan
			unsigned int TacanType           :  2; // Тип установленного оборудования Tacan
			unsigned int TacanChannel        :  7; // Номер канала Tacan
			unsigned int TacanXY             :  1; // Тип канала Tacan (0 - X, 1 - Y)
			// Средства противодействия
			unsigned int UseIK               :  1; // Идет выброс ЛТЦ
			unsigned int UseDO               :  1; // Идет выброс ДО
			// Топливные баки
			unsigned int UnderwingTanks      :  1; // Наличие подкрыльевых баков
			unsigned int CenterlineTank      :  1; // Наличие подфюзеляжного бака
			unsigned int CenterlineExpTank   :  1; // Наличие подфюзеляжного бака повышенной емкости
			// unDataAlignment[3]
			unsigned int Hit                 :  1; // попадание в цель боеприпаса
			// Параметры маршрута
			unsigned int RouteClosed         :  1; // Признак "замкнутости" маршрута
			//
			unsigned int DrogueParachute     :  2; // Тормозной парашют
			// Отказы
			unsigned int FireLE              :  1; // Пожар левого двигателя
			unsigned int FireRE              :  1; // Пожар правого двигателя
			//
			unsigned int NoLaunch            :  1; // при наличии флага, не производить пуски/сбросы по снятию наличия
		};
		unsigned int unDataAlignment[5];
	};
	float          Vn, Ve, Vh;                     // Скорости (Vn, Ve, Vh) цели (м/с)
	float          Vpr;                            // Скорость приборная цели (м/с)
	unsigned short Num_ID;                         // Номер-идентификатор (начиная с "1") цели
	short          Wx, Wy, Wz;                     // Угловые скорости цели (упаковка доп.код ст.б 4 рад/с)
	int            nBort;                          // Номер борта
	unsigned char  EngineL, EngineR;               // Обороты двигателей (%)
	union { // Состояние подвески
		unsigned short l[2];
		struct {
			unsigned short Code              :  7; // Признак АСП ТП (Код оружия)
			unsigned short N_Cxx             :  7; // Количество снарядов/бомб на подвеске
			unsigned short Nal               :  1; // Наличие груза
			unsigned short ZG                :  1; // Захват ГСН
			unsigned short AttackedAimID     : 16; // Идентификатор захваченной цели (в настоящий момент просто индекс в массиве целей)
		};
	} Weapon[dTargetWeaponMaxCount];
	unsigned char  Code_AB;                        // Код подвешенных АБ
	unsigned char  N_NO;                           // Количество патронов ВПУ
	short          AimMarkFiY, AimMarkFiZ;         // Направление прицельной марки в связанной СК (упаковка доп.код ст.б 90град)
	unsigned short AttackedAimID;                  // Идентификатор атакуемой цели (в настоящий момент просто индекс в массиве целей)
	long           GroundAimLat, GroundAimLon;     // Широта, долгота точки прицеливания (при работе по земле) (упаковка доп.код ст.б 180град)
	short          GroundAimAlt;                   // Высота точки прицеливания (при работе по земле) (метр)
	unsigned short Otnos_AB;                       // Относ авиабомбы (метр)
	unsigned short LockedAimID[dTargetLockedAimMaxCount];// Идентификаторы целей, сопровождаемых БРЛС/ОЛС  (в настоящий момент просто индексы в массиве целей)
	unsigned int   R098[10];                       // Информация для групповых действий
	unsigned short Gt;                             // Запас топлива (кг)
	unsigned short FreqGD;                         // Частота группового взаимодействия
	unsigned char  N_IK;                           // Остаток ИК патронов
	char           chReserve[3];                   // Резерв
};
//-----------------------------------------------------------------------------
// Способ управления
enum EControlMode {
    cmNone = 0,    //
	cmComb,             //  Комбинированный
	cmENR,              //  Маршрутный с ЛУР
	cmOVR,              //  Маршрутный с пролетом
	cmDRC,              //  Путевой  (по-умолчанию)
	cm_Max_};           //  способ пролета
//------------------------------------------------------------------------------
struct CTargetWPT
{// Структура "ППМ цели"
	double dblLatitude;                           // Широта цели после ППМ-а (радианы)
    double dblLongitude;                          // Долгота цели после ППМ-а (радианы)
	float fltAltitude;                            // Высота цели эталонная после ППМ-а (м)
	float fltVelocity;                            // Скорость приборная цели после ППМ-а (м/с)
	unsigned char ControlMethod;                  // Способ пролета ППМ ( EControlMode ) (по-умолчанию: cmDRC)
	unsigned int FutureRange;                     // Дальность упреждения (м)  (по-умолчанию: 20000м)
	float Heading;                                // Курс заход (рад)  (по-умолчанию: 0)
	char chReserve[ 23 ];                         // Резерв
};
//------------------------------------------------------------------------------
struct CTargetAttributes
{// Структура "Атрибуты цели"
	unsigned short Num_ID;      // Номер-идентификатор (начиная с "1") цели
	char Reserve_01[8];         // Резерв
	union
	{// "Атрибуты цели"
		struct
		{
			unsigned int unTargetState            :  8; // Состояние объекта
			unsigned int unMoveState              :  8; // Состояние движения объекта
			unsigned int unStateIdent             :  6; // Госопознавание
			unsigned int unJammer                 :  8; // Помехопостановщик
			unsigned int unLaserDesignation       :  2; // Признак "Лазерный подсвет цели"
			unsigned int RL_Tx                    :  1; // "1" - излучение БРЛС
			unsigned int Ammo                     :  1; // Наличие боекомплекта
			// Параметры оборудования Tacan
			unsigned int TacanType                :  2; // Тип установленного оборудования Tacan
			unsigned int TacanChannel             :  7; // Номер канала Tacan
			unsigned int TacanXY                  :  1; // Тип канала Tacan (0 - X, 1 - Y)
			// Параметры маршрута
			unsigned int RouteClosed              :  1; // Признак "Маршрут замкнут"
		};
		unsigned int unDataAlignment[5];
    };
	char Reserve_02[20];        // Резерв
};
//------------------------------------------------------------------------------
struct TModelTarget
{
	TModelHeader ModelHeader;                     // Обязательный заголовок
	CTarget Trgt[dTargetsMaxCount];               // Список информации о 30-ти целях (любых - воздушных и наземных)
	unsigned char NumTrgt;                        // Количество активных целей в массиве
	double Time;                                  // Время текущее (ЧЧ:ММ:СС.000)
};
//------------------------------------------------------------------------------
typedef TModelTarget TModelTargets;
//------------------------------------------------------------------------------

#pragma pack(pop)


#endif

