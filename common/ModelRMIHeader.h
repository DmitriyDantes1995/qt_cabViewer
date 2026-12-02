// 22.09.2022 г. 12:00
//---------------------------------------------------------------------------

#ifndef ModelRMIHeaderH
#define ModelRMIHeaderH
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
//---------------------------------------------------------------------------

#include "ModelCommonHeader.h"
//---------------------------------------------------------------------------

#if !defined( AGO__SU30KN )
  #define AGO__SU30KN
#endif
//---------------------------------------------------------------------------

  #define dModelControl_MaxCount           150// Максимальное число "управляемых моделей"
//---------------------------------------------------------------------------

// Параметры для объектов структуры "Взлетно-Посадочная Полоса" ("ВПП")
//->
  // Типы покрытия ВПП
  //->
  #define dRunwaySurface_Concrete       0x0001// Бетонное покрытие ВПП
  #define dRunwaySurface_Soil           0x0002// Грунтовое покрытие ВПП
  //<-

  // Состояния покрытия ВПП
  //->
  #define dRunwayState_Dry              0x0001// Покрытие ВПП - "Сухое" (для бетонных ВПП)
  #define dRunwayState_Wet              0x0002// Покрытие ВПП - "Мокрое" (для бетонных ВПП)
  #define dRunwayState_Ice              0x0004// Покрытие ВПП - "Обледеневшее" (для бетонных ВПП)
  #define dRunwayState_Hard             0x0008// Покрытие ВПП - "Твёрдое" (для грунтовых ВПП)
  #define dRunwayState_Soft             0x0010// Покрытие ВПП - "Мягкое" (для грунтовых ВПП)
  #define dRunwayState_Boggy            0x0020// Покрытие ВПП - "Вязкое" (для грунтовых ВПП)
  #define dRunwayState_Snow             0x0040// Покрытие ВПП - "Укатанный снег" (для грунтовых ВПП)
  //<-
//<-
//---------------------------------------------------------------------------

// Для "Навигационной базы данных самолёта"
//->
  #if defined( dSu25 ) || defined( dMiG23ML ) || defined( dMiG23BN )
    // Для "Навигационной базы данных" самолётов: "Су-25", "МиГ-23"
    //->
    #define dNavDBase_Airfields_Count        4// Кол-во Аэродромовов в "Навигационной базе данных самолёта"
    #define dNavDBase_RB_SRNSs_Count         4// Кол-во РМ-ов РСБН в "Навигационной базе данных самолёта"
    #define dNavDBase_GeoNavPoints_Count     3// Кол-во Геодезических (географических) навигационных точек в "Навигационной базе данных самолёта"
    //<-
  #elif defined( dSu27_UB ) || defined( AGO__SU30KN )
    // Для "Навигационной базы данных" самолётов: "Су-27", "Су-30"
    //->
    #define dNavDBase_Airfields_Count        3// Кол-во Аэродромовов в "Навигационной базе данных самолёта"
    #define dNavDBase_RB_SRNSs_Count         5// Кол-во РМ-ов РСБН в "Навигационной базе данных самолёта"
    #define dNavDBase_GeoNavPoints_Count     8// Кол-во Геодезических (географических) навигационных точек в "Навигационной базе данных самолёта"
    //<-
  #else
    // Для "Навигационной базы данных" самолёта "МиГ-29 9.13"
    //->
    #define dNavDBase_Airfields_Count        3// Кол-во Аэродромовов в "Навигационной базе данных самолёта"
    #define dNavDBase_RB_SRNSs_Count         3// Кол-во РМ-ов РСБН в "Навигационной базе данных самолёта"
    #define dNavDBase_GeoNavPoints_Count     3// Кол-во Геодезических (географических) навигационных точек в "Навигационной базе данных самолёта"
    //<-
  #endif
//<-
//---------------------------------------------------------------------------

// Типы навигационных объектов
//->
  #define dNavObj_Type_GeoNavPoint           1// Тип навигационного объекта - "Геодезическая (географическая) навигационная точка" ("ППМ")
  #define dNavObj_Type_Airfield              2// Тип навигационного объекта - "Аэродром"
  #define dNavObj_Type_RB_SRNS               3// Тип навигационного объекта - "РМ РСБН"
  #define dNavObj_Type_IndividualNDB         4// Тип навигационного объекта - "ПРС"
  #define dNavObj_Type_RB_Tacan              5// Тип навигационного объекта - "РМ Tacan"
  #define dNavObj_Type_RB_VOR                6// Тип навигационного объекта - "РМ VOR"
  #define dNavObj_Type_OPM                   7// Тип навигационного объекта - "ОПМ"
  #define dNavObj_Type_Route                 8// Тип навигационного объекта - "Маршрут"
  #define dNavObj_Type_Zone                  9// Тип навигационного объекта - "Зона"
  #define dNavObj_Type_VHF                  10// Тип навигационного объекта - "УКВ-частота радиосвязи"
  #define dNavObj_Type_Orient               11// Тип навигационного объекта - "Ориентир"
  #define dNavObj_Type_HF                   12// Тип навигационного объекта - "КВ-частота радиосвязи"
//<-
//---------------------------------------------------------------------------

// Каналы АРК
//->
  #define dADF_ChannelCountMAX              16// Максимальное количество каналов АРК
  // Количество используемых каналов АРК
  //->
  #if defined( dYak18_T36 )
    #define dADF_ChannelCount                0
  #elif defined( dSu27_UB )
    #define dADF_ChannelCount                8
  #elif defined( AGO__SU30KN )
    #define dADF_ChannelCount                8
  #elif defined( dMiG21 )
    #define dADF_ChannelCount                9
  #else
    #define dADF_ChannelCount                4
  #endif
  //<-
  #define dADF_Type_Airfield          dNavObj_Type_Airfield// Тип канала АРК - "Аэродромный"
  #define dADF_Type_IndividualNDB     dNavObj_Type_IndividualNDB// Тип канала АРК - "Отдельно стоящая ПРС"
//<-
//---------------------------------------------------------------------------

// Вооружение
//->
  #define dWeaponHangerMaxCount             16// Максимальное количество точек подвески
//<-
//---------------------------------------------------------------------------

// Количество воздушных зон (воздушных участков высот) ветра
  #define dWindZone_Count                    8
//---------------------------------------------------------------------------

// Юстировка
  // Количество мест расположения объектов юстировки АСП/ИКШ/ИЛС
  #define dAdjustHUD_LocationCount           5
//---------------------------------------------------------------------------

  #define dMsnRTE_ObjMaxCount               24// Максимальное кол-во объектов (точек) в маршруте задания
//---------------------------------------------------------------------------


struct CNavigationDataBase
{// Структура "Навигационная база данных самолёта"

  // "Навигационная база данных" передаётся массивом по формату:
  //->
      // Заголовок пакета для обмена буфером данных (см. файл "MailMessages.h")
      // Кол-во Аэродромовов
      // Аэродромы
      // Кол-во РМ-ов РСБН
      // РМ-ы РСБН
      // Кол-во Геодезических (географических) навигационных точек
      // Геодезические (географические) навигационные точки
  //<-
  unsigned char uchAirfield_Count;// Кол-во Аэродромовов
  // Аэродромы
  struct CAirfield
  {
    double dblLatitude;// (рад) - широта
    double dblLongitude;// (рад) - долгота
    float fltPsiRunway;// (рад) - курс ВПП
    unsigned short int ushnChKKpos_RB_SRNS;// ЧКК РМ РСБН (ЧКК посадочный)
  };

  unsigned char uchRB_SRNS_Count;// Кол-во РМ-ов РСБН
  // РМ-ы РСБН
  struct CRB_SRNS
  {
    double dblLatitude;// (рад) - широта
    double dblLongitude;// (рад) - долгота
    unsigned short int ushnChKKnav_RB_SRNS;// ЧКК РМ РСБН (ЧКК навигационный)
  };

  unsigned char uchGeoNavPoint_Count;// Кол-во Геодезических (географических) навигационных точек
  // Геодезические (географические) навигационные точки
  struct CGeoNavPoint
  {
    double dblLatitude;// (рад) - широта
    double dblLongitude;// (рад) - долгота
  };
};
//---------------------------------------------------------------------------

struct CAircraftPosition
{// Структура "Место стоянки самолета"
  double dblLatitude;// (рад) - широта
  double dblLongitude;// (рад) - долгота
  float fltAltitude;// (м) - высота над уровнем моря
  float fltParkingHeading;// (рад) - курс стоянки (от 0 до 2PI)
  float fltMagneticDeclination;// (рад) - магнитное склонение
  float fltRoll;// (рад) - крен
  float fltPitch;// (рад) - тангаж
  char chReserve[ 16 ];// Резерв
};
//---------------------------------------------------------------------------

/*
struct CADF_Channel
{// Структура "Канал АРК"
  unsigned short int ushnNumber;// Номер из "Базы данных":
                                     // "0" - номер не задан.
  unsigned char uchType;// Тип:
                             // "0" - тип не задан;
                             // "2" - аэродромный;
                             // "4" - ПРС.
  char chReserve;// Резерв
};
//---------------------------------------------------------------------------
*/
struct CADF_Channel
{// Структура "Канал АРК"
  // Номер канала ("0" - номер (канал) не задан)
  unsigned short int number;
  // Номер (начиная с "1") навигационного объекта (номер РМ ПРС) из "Навигационной Базы Данных"
  // ("0" - номер (канал) не задан)
  unsigned short int navObj_Number;
  // Тип навигационного объекта (тип РМ ПРС):
  // "0" - тип не задан;
  // "2" - аэродромный РМ ПРС (РМ ДПРС или РМ БПРС);
  // "4" - РМ ПРС.
  unsigned char navObj_Type;
  union
  {
    struct
    {
      // Признак "Средний (или ближний) РМ ПРС системы посадки (РМ БПРС)"
      unsigned char LS_LM               :  1;
      unsigned char Attributes_reserve  :  7;// Резерв
    };
    unsigned char ADF_Attributes;
  };
  // Частота настройки канала (частота РМ ПРС или РМ ДПРС)
  double freq;
  // Частота настройки канала (частота РМ БПРС)
  double LM_Freq;
  char reserve[ 19 ];// Резерв
};
//---------------------------------------------------------------------------

struct CFuel
{// Структура "Топливные параметры"
  union
  {
    struct
    {
      unsigned int VentralTank         :  2;// Наличие подфюзеляжного бака:
                                                 // "0" - отстствие бака;
                                                 // "1" - стандартный подфюзеляжный бак;
                                                 // "2" - подфюзеляжный бак повышенной ёмкости.
      unsigned int UW_Tanks_1_2        :  2;// Наличие подкрылевых баков 1, 2:
                                                 // "0" - отстствие баков;
                                                 // "1" - подкрылевой бак 1;
                                                 // "2" - подкрылевой бак 2.
      unsigned int UW_Tanks_3_4        :  2;// Наличие подкрылевых баков 3, 4:
                                                 // "0" - отстствие баков;
                                                 // "1" - подкрылевой бак 3;
                                                 // "2" - подкрылевой бак 4.
      unsigned int FT_Reserve          : 26;// Резерв
    };
    unsigned int FuelDropTanks;// Наличие подвесных топливных баков
  };
  unsigned int FuelMass;// (кг) - масса топлива
  float FuelDensity;// (г/см3) - плотность топлива
  unsigned int FuelVolume;// (л) - объём топлива
  union
  {
    struct
    {
      unsigned char UnlimitedFuel  :  1;// Признак "Бесконечное количество топлива":
                                             // "1" - признак установлен.
      unsigned char O_Reserve      :  7;// Резерв
    };
    unsigned char Options;
  };
  char chReserve[ 14 ];// Резерв
};
//---------------------------------------------------------------------------

union CRefillOptions// !!! ADD TO UPG !!!
{// Варианты заправки
  struct
  {
    unsigned long Fuel           :  1;// Топливные параметры
    unsigned long OxygenSyst     :  1;// Кислородные системы
    unsigned long PneumaticSyst  :  1;// Пневматические системы
  };
  unsigned long Data;
};
//---------------------------------------------------------------------------

struct CRefill// !!! ADD TO UPG !!!
{// Структура "Параметры заправки"
  CRefillOptions RefillOptions;// Варианты заправки
  CFuel Fuel;// Топливные параметры
};
//---------------------------------------------------------------------------

struct CCloudsCover
{// Структура "Облачность"
  unsigned char uchCloudAvailability;// Наличие облаков:
                                          // "1" - наличие.
  float fltAltitude;// (м) - высота над уровнем моря
  float fltThickness;// (м) - толщина облаков
  double dblCentreZone_Latitude;// (рад) - широта центра зоны облачности
  double dblCentreZone_Longitude;// (рад) - долгота центра зоны облачности
  float fltZone_Radius;// (м) - радиус зоны облачности
  unsigned char uchCloudIntensity;// Бальность облачности:
                                       // "0" - облачность отсутствует;
                                       // "1" - низкая;
                                       // "2" - средняя;
                                       // "3" - высокая.
  char chReserve[ 4 ];// Резерв
};
//---------------------------------------------------------------------------

struct CPrecipitations
{// Структура "Атмосферные осадки"
  unsigned char uchPreciptAvailability;// Наличие осадков:
                                            // "1" - наличие.
  double dblCentreZone_Latitude;// (рад) - широта центра зоны осадков
  double dblCentreZone_Longitude;// (рад) - долгота центра зоны осадков
  float fltZone_Radius;// (м) - радиус зоны осадков
  char chReserve[ 20 ];// Резерв
};
//---------------------------------------------------------------------------

struct CFog
{// Структура "Туман"
  unsigned char uchFogAvailability;// Наличие тумана:
                                        // "1" - наличие.
  float fltFogVisibilityLimit;// (м) - граница видимости в тумане
  double dblCentreZone_Latitude;// (рад) - широта центра зоны тумана
  double dblCentreZone_Longitude;// (рад) - долгота центра зоны тумана
  float fltZone_Radius;// (м) - радиус зоны тумана
  char chReserve[ 4 ];// Резерв
};
//---------------------------------------------------------------------------

struct CWind
{// Структура "Ветер"
  unsigned char uchWindAvailability;// Наличие ветра на участке высот:
                                         // "1" - наличие.
  float fltWindVelocity;// (м/с) - скорость ветра на участке высот
  float fltWindDirection;// (рад) - направление ветра на участке высот
  float fltWindValue;// (%) - интенсивность ветра на участке высот
  float fltWindRate;// (%) - частота ветра на участке высот
  char chReserve[ 8 ];// Резерв
};
//---------------------------------------------------------------------------

struct CMeteo
{// Структура "Метео условия"
  char chDayTemperature;// (°C) - температура дня
  short int DayPressureCorrection;// (мм рт. ст.) - поправка к давлению дня
  CCloudsCover AtmosphericClouds;// Атмосферные облака
  CCloudsCover SolidCloudsCover;// Сплошной облачный покров
  CCloudsCover Cumulus;// Кучевые облака
  CPrecipitations Rain;// Дождь
  CPrecipitations Hail;// Град
  CPrecipitations Snow;// Снег
  CPrecipitations SnowCover;// Снежный покров
  CFog Fog;// Туман
  CWind Wind[ dWindZone_Count ];// Ветер
  CWind GustyWind[ dWindZone_Count ];// Порывистый ветер
  char chReserve[ 20 ];// Резерв
};
//---------------------------------------------------------------------------

struct CTurbulence
{// Структура "Турбулентность"
  unsigned char uchTurbulenceAvailability;// Наличие турбулентности:
                                               // "1" - наличие.
  double dblCentreZone_Latitude;// (рад) - широта центра зоны турбулентности
  double dblCentreZone_Longitude;// (рад) - долгота центра зоны турбулентности
  float fltZone_Radius;// (м) - радиус зоны турбулентности
  float fltTurbulenceValue;// (%) - значение интенсивности турбулентности
  char chReserve[ 16 ];// Резерв
};
//---------------------------------------------------------------------------

struct CReferencePoint
{// Структура "Точка привязки текущей зоны полётов"
  double dblLatitude;// (рад) - широта
  double dblLongitude;// (рад) - долгота
  unsigned short int ushnCoordtSystem;// Системы координат (проекция и эллипсоид):
                                           // Системы координат определены как "enum CoordSys" в файле "..\\Common\TransMercator.h".
  char chReserve[ 30 ];// Резерв
};
//---------------------------------------------------------------------------

struct CDate
{// Структура "Дата"
  unsigned int unYear;// Год
  unsigned int unMonth;// Месяц
  unsigned int unDay;// День
};
//---------------------------------------------------------------------------

struct CRunway
{// Структура "Взлетно-Посадочная Полоса" ("ВПП")
  unsigned long ulRunwaySurface;// Тип покрытия ВПП:
                                     // "0x0001" - Бетонное покрытие ВПП;
                                     // "0x0002" - Грунтовое покрытие ВПП.
  unsigned long ulSurfaceState;// Состояние покрытия ВПП:
                                    // "0x0001" - "Сухое" (для бетонных ВПП);
                                    // "0x0002" - "Мокрое" (для бетонных ВПП);
                                    // "0x0004" - "Обледеневшее" (для бетонных ВПП);
                                    // "0x0008" - "Твёрдое" (для грунтовых ВПП);
                                    // "0x0010" - "Мягкое" (для грунтовых ВПП);
                                    // "0x0020" - "Вязкое" (для грунтовых ВПП);
                                    // "0x0040" - "Укатанный снег" (для грунтовых ВПП).
  char chReserve[ 16 ];// Резерв
};
//---------------------------------------------------------------------------

struct CInitData
{// Структура "Начальные условия"
  unsigned int unFlightArea_Number;// Номер района полётов
  long lGeoZone_Number;// Номер географической зоны ("-1" - номер не определён)
  CReferencePoint ReferencePoint;// Точка привязки текущей зоны полётов
  CDate TakeOffDate;// Дата вылета
  unsigned long ulTakeOffTime;// (сек) - время вылета
  unsigned long ulTakeOffUTCTime;// (сек) - UTC-время вылета
  unsigned short int ushnAirfieldNumber;// Номер аэродрома из "Базы данных"
  CAircraftPosition AircraftPosition;// Место стоянки самолета
  float fltFlightHeading;// (рад) - курс взлёта
  unsigned char uchFlightHeadingDirection;// Курс (направление) взлёта:
                                               // "1" - курс обратный.
  float fltVelocity;// (м/с) - скорость
  char chReserve[ 28 ];// Резерв
};
//---------------------------------------------------------------------------

struct CIsing
{// Структура "Обледенение"
  unsigned char uchIsingAvailability;// Наличие обледенения:
                                          // "1" - наличие.
  unsigned short int ushnIsingIntensity;// Степень обледенения:
                                             // "0" - обледенение отсутствует;
                                             // "1" - обледенение слабое;
                                             // "2" - обледенение среднее;
                                             // "3" - обледенение сильное.
  char chReserve[ 9 ];// Резерв
};
//---------------------------------------------------------------------------

union CModelControls
{// Управление моделями
  struct CModelState
  {// Состояние модели:
    unsigned char uchPause  :  1;// Пауза:
                                      // "1" - пауза.
  } State;

  unsigned char uchDataAlignment;
};
//---------------------------------------------------------------------------

struct CPPD_SP
{// Структура "ППД-СП" ("ППД-СП" - "Пульт Подготовки Данных Системы Помех")
  unsigned char uchSalvo1;// Залп-1
  unsigned char uchSalvo2;// Залп-2
  float fltInterval1;// (сек) - интервал-1
  float fltInterval2;// (сек) - интервал-2
  unsigned char uchSeriesAir;// Серия - "ВОЗДУХ"
  unsigned char uchSeriesZRK;// Серия - "ЗРК"
  unsigned char uchLoadCartridgeLTZH;// Признак "Перезарядить патроны ЛТЦ":
                                          // "1" - перезарядить.
  char chReserve[ 12 ];// Резерв
};
//---------------------------------------------------------------------------

struct CCockpitControls
{// Структура "Управление кабиной"
  union CJoystickControl
  {
    struct
    {// Управление от джойстика
      unsigned char unRUS         :  1;// Управление РУСом от джойстика:
                                            // "1" - управление от джойстика.
      unsigned char unRUDs        :  1;// Управление РУДами от джойстика:
                                            // "1" - управление от джойстика.
      unsigned char unTreadles    :  1;// Управление педалями от джойстика:
                                            // "1" - управление от джойстика.
      unsigned char unJC_Reserve  :  5;// Резерв
    } JoystickControl;
    unsigned char jcDataAlignment;
  };

  union
  {
    struct
    {// Управление приводами кабины
      unsigned char unPowerHeadChnl   :  1;// Питание приводов управления по каналу "курс"
      unsigned char unPowerRollChnl   :  1;// Питание приводов управления по каналу "крен"
      unsigned char unPowerPitchChnl  :  1;// Питание приводов управления по каналу "тангаж"
      unsigned char unDC_Reserve      :  5;// Резерв
    } DriveCntrl;
    unsigned char dcDataAlignment;
  };

  char chReserve[ 10 ];// Резерв
};
//---------------------------------------------------------------------------

union CEquipmentControls
{// Структура "Управление оборудованием"
  struct CDeviceControl
  {
    unsigned int unPowerON   :  1;// Включить:
                                       // "1" - включить.
    unsigned int unPowerOFF  :  1;// Выключить:
                                       // "1" - выключить.
  } DeviceControl;

  unsigned int unDataAlignment[ 3 ];
};
//---------------------------------------------------------------------------

union CFormControls
{// Структура "Управление "окном" "формы""
  struct CWindowControls
  {
    unsigned int unComponentsEnabled    :  1;// Возможность управления компонентами в окне:
                                                  // "1" - управление доступно.
    unsigned int unShow                 :  1;// Признак "Показать окно":
                                                  // "1" - показать.
    unsigned int unCloseDestroyEnabled  :  1;// Возможность закрытия и "разрушения" окна:
                                                  // "1" - закрытие и "разрушение" окна доступно.
    unsigned int ClientNumber           :  3;// Номер клиента// !!! ADD TO UPG !!!
    unsigned int unWC_Reserve           : 26;// Резерв
  } WndControl;

  unsigned int unDataAlignment;
};
//---------------------------------------------------------------------------

union CFailuresTerrestrialEquipment
{// Структура "Отказы наземного оборудования"
  struct CFailures
  {
    unsigned int unCompleteFailure             :  1;// Отказ (полный отказ) наземного оборудования:
                                                         // "1" - наличие отказа.
    unsigned int unModificationCharacteristic  :  1;// Изменение характеристик наземного оборудования:
                                                         // "1" - наличие.
    unsigned int unF_Reserve                   : 30;// Резерв
  } Failures;

  unsigned int unDataAlignment[ 3 ];
};
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  enum EEngine_PowerModes// !!! ADD TO UPG !!!
  {// "Режимы мощности двигателя"
    epmNormalPowerMode = 0,// "Нормальный режим" ("Normal power mode" (NPM))
    epmLimitedPowerMode,// "Режим ограниченной мощности" ("Limited power mode" (LPM))
    epmCombatMode/* "Боевой режим" ("Combat mode") или "Режим повышенных температур" (РПТ)
                  * Режим задаётся перед полётом включением в левой нише шасси переключателя "РПТ-МАКС"
                  * (в английском варианте: переключателя "MAKS-RPT" из положения "Normal" в положение "Combat")
                  */
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

union CTools
{// Структура "Сервис"
  struct CServiceWord
  {// Структура "Служебное слово"
    unsigned int unDebug           :  4;// Признак "Режим отладки":
                                             // "1" - установлен признак "Режим отладки".
    unsigned int unCockpitControl  :  4;// Признак "Управление кабиной":
                                             // "1" - установлен признак "Управление кабиной".
    unsigned int unHUD             :  3;// Признак "АСП/ИКШ/ИЛС":
                                             // "1" - установлен признак "Внешний АСП/ИКШ/ИЛС".
    unsigned int Engine_PowerMode  :  3;// Режим мощности двигателя (см. "enum EEngine_PowerModes")
    unsigned int unSW_Reserve      : 18;// Резерв
  } ServiceWord;

  unsigned int unDataAlignment[ 3 ];
};
//---------------------------------------------------------------------------

union COptions
{// Структура "Опции"
  struct
  {
    unsigned int UnlimitedFuel         :  1;// Бесконечное количество топлива
    unsigned int UnlimitedWeapon       :  1;// Неограниченное вооружение
    unsigned int EnemyAttack           :  1;// Нападение противника
    unsigned int WeaponMass            :  1;// Масса вооружения
    unsigned int RestrictLimitRegimes  :  1;// Ограничение предельных режимов
    unsigned int Trimmer               :  1;// Триммер
  };

  unsigned int unDataAlignment[ 5 ];
};
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CObservation
  {// Структура "Наблюдение"
    union
    {
      struct
      {
        unsigned int FromGround    :  2;// Наблюдение с земли
        unsigned int Search        :  3;// Слежение
        unsigned int unDA_Reserve  : 27;// Резерв
      };

      unsigned int unDataAlignment[ 2 ];
    };
    unsigned short int Observer;// Наблюдатель
    unsigned short int TargetIndex;// Объект наблюдения (цель)
    float fltRotationSpeed;// (рад/с) - скорость вращения
    float fltRange;// (м) - дальность
    float fltElevation;// (м) - превышение
    double dblLatitude;// (рад) - широта точки наблюдателя
    double dblLongitude;// (рад) - долгота точки наблюдателя
    float fltAltitude;// (м) - высота над уровнем моря точки наблюдателя
    float fltHAngle;// (рад) - угол наблюдения (направление) по горизонтали
    float fltVAngle;// (рад) - угол наблюдения (направление) по вертикали
    float fltZoom;// Зум
    char chReserve[ 12 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CAirfieldData
  {
    unsigned short int ushnAirfieldNumber;// Номер аэродрома посадки из "Базы данных"
    double dblLatitude;// (рад) - широта
    double dblLongitude;// (рад) - долгота
    float fltPsiRunway;// (рад) - курс ВПП
    float fltMagneticDeclination;
    unsigned char uchHeadingDirection;// Курс (направление) посадки:
                                           // "1" - курс обратный.
    char chReserve[ 21 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CAttack
  {
    unsigned __int64 unAttackerObjs;// Признак "Атакующие объекты":
                                         // "1" - объект атакует.

    char chRez[ 30 ];
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CMission_RouteObj
  {// Структура "Объект (точка) маршрута задания"
    unsigned long Type;// Тип объекта (точки) (начиная с "1") маршрута:
                            // "1" - Геодезическая (географическая) навигационная точка (ППМ);
                            // "2" - Аэродром.
    unsigned long Number;// Номер объекта (точки) (начиная с "1") маршрута
    double Lat;// (рад) - широта объекта (точки) маршрута
    double Lon;// (рад) - долгота объекта (точки) маршрута
    float Alt;// (м) - высота объекта (точки) маршрута
    float FlightVel;// (м/с) - скорость пролёта объекта (точки) маршрута
    double MagnDeclin;// (рад) - магнитное склонение
    double Head;// (рад) - курс объекта
    double HeadApproach;// (рад) - курс захода на объект
    float CircleAlt;// (м) - высота круга
    float DistRemove;// (м) - дальность упреждения (вывода)
    unsigned short int TargetType;// Тип цели
    unsigned char TargetSign;// Признаки цели (цель/не цель)
    unsigned short int SubrangeCode;// Код поддиапазона
    char chReserve[ 27 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CMission_Route
  {// Структура "Маршрут задания"
    unsigned long NumberID;// Номер-идентификатор (начиная с "1") маршрута
    unsigned long Color;// Цвет
    unsigned char LineThickness;// Толщина линии
    char chReserve[ 25 ];// Резерв
    unsigned short int ObjCount;// Кол-во объектов (точек) в маршруте
    CMission_RouteObj Msn_RTEObj[ dMsnRTE_ObjMaxCount ];// Объекты (точки) маршрута задания
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CMission
  {// Структура "Задание"
    unsigned long FileCRC;// Контрольная сумма ("CRC-16 CCITT") файла задания
    unsigned long NumberID;// Номер-идентификатор задания
    unsigned char State;// Состояние задания:
                             // "1" - старт;
                             // "2" - пауза;
                             // "3" - стоп.
    CMission_Route Msn_Route;// Маршрут задания
    char chReserve[ 58 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CDataFile
  {// Структура "Файл данных"
    union
    {
      struct
      {
        unsigned int State         :  4;// Состояние:
                                             // "1" - запись;
                                             // "2" - воспроизведение;
                                             // "3" - cтоп;
                                             // "4" - пауза.
        unsigned int unDA_Reserve  : 28;// Резерв
      };
      unsigned char uchDataAlignment[ 4 ];
    };
    unsigned long ulData[ 2 ];
    unsigned long FrameCount;// Счётчик кадров
    char FileFullName[ 257 ];// Полное имя файла (включая путь)
    char FileName[ 65 ];// Имя файла (без расширения) - дата и номер записи
    char GroupName[ 65 ];// Имя группы
    char SquadName[ 65 ];// Имя отряда
    char Student[ 65 ];// Имя обучаемого
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CWeapon
  {// Структура "Вооружение"
    union
    {
      struct
      {
        unsigned long Change1   :  2;// Признак изменения оружия на ТП 1
        unsigned long Change2   :  2;// Признак изменения оружия на ТП 2
        unsigned long Change3   :  2;// Признак изменения оружия на ТП 3
        unsigned long Change4   :  2;// Признак изменения оружия на ТП 4
        unsigned long Change5   :  2;// Признак изменения оружия на ТП 5
        unsigned long Change6   :  2;// Признак изменения оружия на ТП 6
        unsigned long Change7   :  2;// Признак изменения оружия на ТП 7
        unsigned long Change8   :  2;// Признак изменения оружия на ТП 8
        unsigned long Change9   :  2;// Признак изменения оружия на ТП 9
        unsigned long Change10  :  2;// Признак изменения оружия на ТП 10
        unsigned long Change11  :  2;// Признак изменения оружия на ТП 11
        unsigned long Change12  :  2;// Признак изменения оружия на ТП 12
        unsigned long Change13  :  2;// Признак изменения оружия на ТП 13
        unsigned long Change14  :  2;// Признак изменения оружия на ТП 14
        unsigned long Change15  :  2;// Признак изменения оружия на ТП 15
        unsigned long Change16  :  2;// Признак изменения оружия на ТП 16
      };
      unsigned long ChangeMode;// Признак изменения оружия
    };
    unsigned long Code[ dWeaponHangerMaxCount ];// Код оружия
    unsigned long SubCode[ dWeaponHangerMaxCount ];// Подтип оружия
    unsigned char GunChangeMode;// Признак изменения заряда пушки
    unsigned long GunCartridgeCount;// Количество патронов пушки
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CLocator// !!! ADD TO UPG !!!
  {// Структура "Локатор"
    unsigned short int Liter;// Литер
    union CMode
    {// Структура "Режим"
      struct
      {
        unsigned int W_P          :  1;// Блок "FGM229-80" переключатель "W-P" ("War-Peace" - "Война-Мир"):
                                            // "0" - "W";
                                            // "1" - "P".
        unsigned int TEST_OPS     :  1;// Блок "FGM229-80" переключатель "TEST-OPS":
                                            // "0" - "OPS";
                                            // "1" - "TEST".
        unsigned int unM_Reserve  : 30;// Резерв
      } Mode;
      unsigned int DataAlignment[ 2 ];
    };

    char chReserve[ 20 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  enum EAdjustmentObjects// !!! ADD TO UPG !!!
  {// "Объекты юстировки"
    adjObj_HUD,// АСП/ИКШ/ИЛС
    adjObj_Obj1,// Неизвестный
    adjObj_Obj2,// Неизвестный
    adjObj_Obj3,// Неизвестный
    adjObj_Obj4,// Неизвестный
    adjObj_Count// Количество
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

/*
#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  enum EAdjustmentObjectID// !!! ADD TO UPG !!!
  {// "Идентификаторы объектов юстировки"
    adjObjID_Unknown,// Неизвестный
    adjObjID_HUD,// АСП/ИКШ/ИЛС
    adjObjID_Count// Количество
  };
#pragma pack( pop )
//---------------------------------------------------------------------------
*/

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  enum EAdjustmentObjectLocation// !!! ADD TO UPG !!!
  {// "Идентификаторы расположения (местоположения) объектов юстировки"
    adjObjLocation_Unknown,// Неизвестный
    adjlObjLocation_RMI,// РМИ
    adjObjLocation_RMI_Vis,// Визуализация РМИ
    adjObjLocation_RML,// РМЛ
    adjObjLocation_VRML,// ВРМЛ
    adjObjLocation_Count// Количество
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  struct CAdjustment// !!! ADD TO UPG !!!
  {// Структура "Юстировка"
    unsigned short int ObjID;// Идентификатор объекта юстировки
    unsigned short int ObjLocationID;// Идентификатор расположения (местоположения) объекта юстировки
    float Screen_Size_H;// Размер экрана по горизонтали (соотношение сторон)
    float Screen_Size_V;// Размер экрана по вертикали (соотношение сторон)
    float Position_H;// Пложение по горизонтали
    float Position_V;// Пложение по вертикали
    float Scale_H;// Масштаб по горизонтали
    float Scale_V;// Масштаб по вертикали
    float Angle_H;// (рад) - угол (поворот) по горизонтали
    float Angle_V;// (рад) - угол (поворот) по вертикали
    float LineThickness;// Толщина линии
    char chReserve[ 20 ];// Резерв
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  union CDebugOptions// !!! ADD TO UPG !!!
  {// Структура "Опции отладки"
    struct
    {
      unsigned int DebugMode     :  2;// Режим отладки
      unsigned int Locator_Rec   :  1;// Локатор: запись
      unsigned int unDA_Reserve  : 29;// Резерв
    };

    unsigned int unDataAlignment[ 4 ];
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  // Область данных модели. Размер области данных модели не может превышать "MaxModelDataSize" ("ModelCommonHeader.h")
  struct CModelRMI
  {// Структура "Рабочее Место Инструктора" ("РМИ")
    TModelHeader ModelHeader;// Обязательный заголовок (для всех моделей)

    // Данные модели "Рабочее место инструктора"
    struct CModelRMI_Out
    {
      unsigned long ulLocalTime;// (сек) - время текущее
      unsigned int unAirplaneType;// Тип самолёта
      unsigned char uchShutdown;// Признак "Выключение тренажёра":
                                     // "1" - выключение тренажёра.
      unsigned char uchEmergencyShutdown;// Признак "АВАРИЙНОЕ ВЫКЛЮЧЕНИЕ":
                                              // "1" - АВАРИЙНОЕ ВЫКЛЮЧЕНИЕ.
      unsigned int unWorkingState;// Режим работы:
                                       // "0" - режим - "Подготовка";
                                       // "1" - режим - "Работа".
      unsigned char reserve_01;// Резерв
      unsigned int unLanguageCode;// Код языка интерфейса
      unsigned long ulWorkingTime;// (сек) - время рабочее
      unsigned char uchRadioTransmitter;// "Рация":
                                             // "1" - нажитие на кнопку "Рация".
      unsigned char uchGroundPowerState;// Наземное питание:
                                             // "0" - откл.;
                                             // "1" - вкл.
      union
      {
        struct
        {
          unsigned char uchAirfieldLightsState  :  2;// Аэродромные огни:
                                                          // "0" - откл.;
                                                          // "1" - вкл.
          unsigned char NightLights             :  2;// Ночные огни:
                                                          // "0" - откл.;
                                                          // "1" - вкл.
        };
        unsigned char Illumination;// Освещение
      };
      CInitData InitData;// "Начальные условия"
      CRunway Runway;// "Взлетно-Посадочная Полоса" ("ВПП")
      CFuel Fuel;// Топливные параметры
      CMeteo Meteo;// Метео условия
      CTurbulence Turbulence;// Турбулентность
      CIsing Ising;// Обледенение
      CCockpitControls CockpitControls;// Управление кабиной
      CTools Tools;// "Сервис"
      CObservation Observation;// "Наблюдение"
      CPPD_SP PPD_SP;// "ППД-СП"
      CFailuresTerrestrialEquipment FailuresTerrRadioEquipment;// Отказы наземного радиооборудования
      CAirfieldData Airfield1, AirfieldLand;
      char reserve_02[ 64 ];// Резерв // CADF_Channel ADF_Channel[ dADF_ChannelCountMAX ];// Каналы АРК
      CAttack Attack;// Атака
      unsigned short Targeting_NumID;// Номер-идентификатор (начиная с "1") цели для наведения:
                                          // "0" - цель для наведения не выбрана.
      union
      {
        struct
        {
          unsigned char EngineCranking  :  2;// Признак "Прокрутка двигателя":
                                                  // "1" - "Прокрутка двигателя".
          unsigned char FastStart       :  2;// Признак "Ускоренный запуск":
                                                  // "1" - "Ускоренный запуск".
          unsigned char uchDA_Reserve   :  4;// Резерв
        };
        unsigned char DataAlignment;// Выравнивание
      };
      union
      {
        struct
        {
          unsigned int unNightMode    :  2;// Режим "Ночь":
                                                // "1" - вкл. режима "Ночь".
          unsigned int unShutterMode  :  2;// Режим "Шторка":
                                                // "1" - вкл. режима "Шторка".
          unsigned int unDA1_Reserve  : 28;// Резерв
        };
        unsigned int DataAlignment1[ 2 ];// Выравнивание
      };
      char reserve_03[ 128 ];// Резерв
      CEquipmentControls EquipmentControls_Reserve[ 8 ];// Управление оборудованием ... (резерв)
      CEquipmentControls ProjectorsControls;// Управление проекторами
      CEquipmentControls UPSsControls;// Управление UPS-ами
      CFormControls FormWeapon;// Управление "окном" "Вооружение"
      CFormControls FormFailure, FormFailureSUV;// Управление "окнами" отказов
      CFormControls FormProjectorsControls;// Управление "окном" "Модели управления проекторами"
      CFormControls FormUPSsControls;// Управление "окном" "Модели управления UPS-ами"
      CFormControls FormAdjustmentNSC;// Управление "окном" "Юстировка НСЦ" ("окно" "Модели НСЦ")
      CFormControls FormSound;// Управление "окном" "Звуковые параметры"
      CFormControls FormEquipmentDiagnostics;// Управление "окном" "Диагностика оборудования"
      CFormControls FormVirtualCockpit;// Управление "окном" "Виртуальная кабина"
      CFormControls FormLampCheck;// Управление "окном" "Контроль ламп"
      CFormControls FormCockpitCalibration, FormCockpitCalibration2;// Управление "окнами" "Тарировка датчиков кабины", "Тарировка датчиков кабины 2"
      CFormControls FormAdjustmentHUD;// Управление "окном" "Юстировка АСП/ИКШ/ИЛС"
      CFormControls FormNaveden;// Управление "окном" "Наведение"
      CFormControls FormControls_Reserve[ 34 ];// Управление "окном" ... (резерв)
      CModelControls ModelControls[ dModelControl_MaxCount ];// Управление моделями
      char reserve_04[ 28 ];// Резерв
      COptions Options;// Опции
      CMission Mission;// Задание
      char reserve_05[ 78 ];// Резерв
      CDataFile DataFile;// Файл данных
      char reserve_06[ 21 ];// Резерв
      CLocator Locator;// Локатор// !!! ADD TO UPG !!!
      CAdjustment AdjustHUD[ dAdjustHUD_LocationCount ];// Юстировка АСП/ИКШ/ИЛС
      CDebugOptions DebugOptions;// Опции отладки// !!! ADD TO UPG !!!
    } Out;
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( push, 1 )   // Выравнивание полей структур должно быть на 1 байт
  // Область данных модели. Размер области данных модели не может превышать "MaxModelDataSize" ("ModelCommonHeader.h")
  struct CModelRMON
  {// Структура "Рабочее Место Оператора Наведения"
    TModelHeader ModelHeader;// Обязательный заголовок (для всех моделей)

    // Данные модели "Рабочее Место Оператора Наведения" ("РМОН")
    struct CModelRMON_Out
    {
      unsigned char uchRadioTransmitter;// "Рация":
                                             // "1" - нажитие на кнопку "Рация".
      int nTargetNumber;// Номер (начиная с "1") цели, выбранной для наведения:
                             // "0" - цель для наведения не выбрана.
      CFormControls FormNaveden;// Управление "окном" "Наведение"
      CFormControls FormControls_Reserve[ 10 ];// Управление "окном" ... (резерв)
    } Out;
  };
#pragma pack( pop )
//---------------------------------------------------------------------------

#pragma pack( pop )
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
#endif
//---------------------------------------------------------------------------

