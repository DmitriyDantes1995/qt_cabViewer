/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelCommonHeader.h                                               |
| Copyright (c) Russian Avionics, 2017                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| Common header file for all equipment models                                  |
|******************************************************************************/
#ifndef ModelCommonHeaderH
#define ModelCommonHeaderH

#include <windows.h>
#pragma pack(push,1)

#define MaxModelCount                     42
#define MaxModelDataSize                  0x10000 // 64k байт на каждую модель - System Granularity GetSystemInfo
#define MaxNameSize                       32 // Максимальная длина имен

//Базовый порт дла адаптеров и внешних программ
#define RANET_UDP_BASE_PORT               6050
// Кабина
#define RANET_UDPCOCPITADAPT_PORT         RANET_UDP_BASE_PORT+100 // Aдаптер Кабины в RANET
#define RANET_UDPCOCPIT_PORT              RANET_UDP_BASE_PORT+101 // Кабина (контроллер)
#define RANET_UDPCOCPIT_TECH_PORT         RANET_UDP_BASE_PORT+102 // Кабина (контроллер) технологический порт
// Визуализация
#define RANET_UDPVISADAPT_PORT            RANET_UDP_BASE_PORT+14  // Aдаптер Визуализации в RANET
#define RANET_UDPVIS_PORT                 RANET_UDP_BASE_PORT+4   // Визуализация
#define RANET_UDPEQUIP_PORT               RANET_UDP_BASE_PORT+6   // Дублирующие приборы
#define RANET_UDPVISINIT_PORT             RANET_UDP_BASE_PORT+5   // Юстировки НСЦ и экранов
// ИЛС ( АСП )
#define RANET_UDPILS_PORT                 RANET_UDPVIS_PORT       // ИЛС
// Диагностика
#define RANET_UDPDIAGSERVER_PORT          RANET_UDP_BASE_PORT+18  // Диагностика тренажера сервер
#define RANET_UDPDIAGCLIENT_PORT          RANET_UDP_BASE_PORT+8   // Диагностика тренажера клиенты
// Звук
#define RANET_UDPSOUND_PORT               RANET_UDP_BASE_PORT+9   // Радиосвязь по сети

// Идентификаторы типов самолетов
#define ID_PLANETYPE_NONE                  0
#define ID_PLANETYPE_MIG29_913_LVOV        1
#define ID_PLANETYPE_MIG29_SMT_ALGIR       2
#define ID_PLANETYPE_SU25_SUDAN            3
#define ID_PLANETYPE_MIG29_913_SE_SUDAN    4
#define ID_PLANETYPE_MIG29_913_SM_SYRIA    5
#define ID_PLANETYPE_YAK18T36_RUSSIA       6
#define ID_PLANETYPE_MIG21_BIS_SYRIA       7
#define ID_PLANETYPE_MIG23_ML_SYRIA        8
#define ID_PLANETYPE_MIG23_BN_SYRIA        9
#define ID_PLANETYPE_SU27_UB_VIETNAM      10
#define ID_PLANETYPE_MIG29_913_S_SERBIA   11
#define ID_PLANETYPE_MIG29_UPG_INDIA      12
#define ID_PLANETYPE_SU30_KN_ANGOLA       13

// Текущие установки
#define ID_PLANETYPE_CURRENT              ID_PLANETYPE_SU30_KN_ANGOLA // Текущий тип самолета
#define ID_PLANEINDEX_CURRENT             0                           // Текущий номерсамолета
#define ID_PLANEVERSION_CURRENT           0                           // Текущая версия программного обеспечения

// Базовый номер борта
#if ID_PLANETYPE_CURRENT == ID_PLANETYPE_MIG29_913_LVOV
    #define PLANE_BASE_BORT_NUMBER        9130
#else
    #if ID_PLANETYPE_CURRENT == ID_PLANETYPE_MIG29_SMT_ALGIR
        #define PLANE_BASE_BORT_NUMBER    9190
    #else
        #define PLANE_BASE_BORT_NUMBER       0
    #endif
#endif

// Базовый индекс тренажера (см PlaneIndex в RaNet.ini)
#define BASE_STBP_PLANE_INDEX                0
#define BASE_PT_PLANE_INDEX               1000

// Номера моделей оборудования
#define IMIT_INDEX_ARK_22                  0  // "ImitARK_22" (АРК)
#define MODEL_INDEX_COCPITADAPT            1  // "ModelCocpitAdapt"
#define MODEL_INDEX_SPARE1                 2  // "SPARE 1"
#define MODEL_INDEX_DINSTRADAPT            3  // "ModelDInstrAdapt"
#define MODEL_INDEX_EKRAN                  4  // "ModelEkran"
#define MODEL_INDEX_FAILURE                5  // "ModelFailure"
#define MODEL_INDEX_SPARE2                 6  // "SPARE 2"
#define MODEL_INDEX_ILS                    7  // "ModelILS"
#define MODEL_INDEX_KAB                    8  // "ModelKab"
#define IMIT_INDEX_VIM_95                  9  // "ImitVIM_95"
#define MODEL_INDEX_LOCATOR               10  // "ModelLocator"
#define MODEL_INDEX_MATH                  11  // "ModelMath"
#define MODEL_INDEX_NAV                   12  // "ModelNav"
#define MODEL_INDEX_NAVED                 13  // "ModelNaved"
#define MODEL_INDEX_NOISEJET              14  // "ModelNoiseJet"
#define MODEL_INDEX_NSC                   15  // "ModelNSC"
#define MODEL_INDEX_PRJCTRL               16  // "ModelPrjtionControl"
#define IMIT_INDEX_VND_94                 17  // "ImitVND_94"
#define MODEL_INDEX_RMI                   18  // "ModelRMI"
#define MODEL_INDEX_SPARE3                19  // "SPARE 3"
#define IMIT_INDEX_A_317_003              20  // "ImitA_317_003" (РСБН)
#define MODEL_INDEX_SIGNTAB               21  // "ModelSignTab"
#define MODEL_INDEX_SO                    22  // "ModelSO"
#define MODEL_INDEX_SOUND                 23  // "ModelSound"
#define MODEL_INDEX_SOUND2                24  // "ModelSound2"
#define MODEL_INDEX_SOUND3                25  // "ModelSound3"
#define MODEL_INDEX_SOUND4                26  // "ModelSound4"
#define MODEL_INDEX_SPO                   27  // "ModelSPO"
#define MODEL_INDEX_SUV                   28  // "ModelSUV"
#define MODEL_INDEX_SUV_VP                29  // "ModelSUV"
#define MODEL_INDEX_SYSON                 30  // "ModelSysOn"
#define MODEL_INDEX_TARGET                31  // "ModelTargets"
#define MODEL_INDEX_VISADAPT              32  // "ModelVisAdapt"
#define MODEL_INDEX_VOICESYS              33  // "ModelVoiceSys"
#define MODEL_INDEX_COCPITADAPT2          34  // "ModelCocpitAdapt2"
#define MODEL_INDEX_DINSTRADAPT2          35  // "ModelDInstrAdapt2"
#define MODEL_INDEX_ILS2                  36  // "ModelILS2"
#define MODEL_INDEX_KAB2                  37  // "ModelKab2"
#define MODEL_INDEX_MATH2                 38  // "ModelMath2"
#define MODEL_INDEX_SOUND5                39  // "ModelSound5"
#define MODEL_INDEX_MFI1                  40  // "ModelMFI1"
#define MODEL_INDEX_MFI2                  41  // "ModelMFI2"


// Разрешение контроля информационных сообщений для диагностики
#define VERIFY_RANET_MODELS                1


typedef char TModelName           [MaxNameSize  ];
extern TModelName ModelNames      [MaxModelCount]; // Кросс-массив имен моделей оборудования
extern char       CommonMemoryName[MaxNameSize  ]; // Имя общей области памяти
extern char       SRaNETRegKey[64];

//Находим номер модели по ее имени в массиве имен моделей
int __fastcall ModelIndexByName(char *ModelName);


//Заголовок секции общей области памяти для каждой модели оборудования
//ВНИМАНИЕ! При изменении структуры заголовка ОБЯЗАТЕЛЬНО ИЗМЕНИТЬ номер версии
//========  RANET_VERSION в RNMain.h и ПЕРЕСОБРАТЬ RaNET.exe, чтобы планировщики
//          с разным форматом пакетов не соединялись между собой и не падали.
#ifndef RANETTYPES_H
enum TDiagMsgType {dmUnknown,dmOk,dmWarning,dmError}; //Тип данных для поля Messages (2 бита)

typedef struct {
  //Область данных для записи сервисом (модель только читает) ******************
  //Идентификация модели
  unsigned char ModelIndex;               //  0 Номер модели c 0 (как в списке имен ModelNames)
  char          Name[32]  ;               //  1 Идентификатор модели из ModelNames, совпадает с именем выполняемого файла модели "*.exe" (без расширения)
  //Идентификация тренажера
  unsigned char PlaneType;                // 33 Идентификатор самолета
  unsigned char PlaneIndex;               // 34 Номер самолета
  unsigned char PlaneVersion;             // 35 Версия протокола обмена
  unsigned char Reserve0;                 // 36
  unsigned int  IP;                       // 37 IP-адрес сервиса на котором запущена модель
  //Информационные сообщения
  union {
    unsigned int Messages;                // 41 Признаки состояния модели
    struct {
      unsigned int  Message01 : 2;        // 41 Диагностическое сообщение №1
      unsigned int  Message02 : 2;        // 41 Диагностическое сообщение №2
      unsigned int  Message03 : 2;        // 41 Диагностическое сообщение №3
      unsigned int  Message04 : 2;        // 41 Диагностическое сообщение №4
      unsigned int  Message05 : 2;        // 41 Диагностическое сообщение №5
      unsigned int  Message06 : 2;        // 41 Диагностическое сообщение №6
      unsigned int  Message07 : 2;        // 41 Диагностическое сообщение №7
      unsigned int  Message08 : 2;        // 41 Диагностическое сообщение №8
      unsigned int  Message09 : 2;        // 43 Диагностическое сообщение №9
      unsigned int  Message10 : 2;        // 43 Диагностическое сообщение №10
      unsigned int  Message11 : 2;        // 43 Диагностическое сообщение №11
      unsigned int  Message12 : 2;        // 43 Диагностическое сообщение №12
      unsigned int  Message13 : 2;        // 43 Диагностическое сообщение №13
      unsigned int  Message14 : 2;        // 43 Диагностическое сообщение №14
      unsigned int  Message15 : 2;        // 43 Диагностическое сообщение №15
      unsigned int  Message16 : 2;        // 43 Диагностическое сообщение №16
    };
  };
  //Битовые поля состояния модели
  union {
    struct {
      unsigned char StopModel : 1;        // 45 Команда от сервиса модели: остановиться и вернуть системе ресурсы
      unsigned char Pause     : 1;        // 45 Команда от сервиса модели: приостановить работу, не выгружаясь (пауза)
      unsigned char ReadOnly  : 1;        // 45 Команда от сервиса модели: приостановить запись в область данных модели
      unsigned char Autonom   : 1;        // 45 Команда от сервиса модели: приостановить самостоятельные выдачу в сеть и прием из сети (для адаптеров)
      unsigned char Playing   : 1;        // 45 Команда от сервиса модели: приостановить запись данных в общую память, пока идет воспроизведение уже записанных данных
      unsigned char Verify    : 1;        // 45 Разрешение контроля информационных сообщений для диагностики
    };
    unsigned char DataAlignment;
  };

  //Область данных для записи сервисом и моделью *******************************
  DWORD         FrameCount;               // 46 Счетчик циклов работы модели для поддержки WatchDog-таймера
                                          // FrameCount Тикает всегда независимо от режимов Pause, ReadOnly, Autonom, Playing
  //Размер области данных модели (включая этот заголовок TModelHeader), расположенной в начале буфера модели
  //Если WriteSize = 0, то выходные данные модели не готовы, или модель не работает
  //В это поле пишет размер своих данных модель после окончания записи в буфер,
  //или сервис пишет "0", когда закончил передавать обновленные данные модели на другие компьютеры
  unsigned int WriteSize;                 // 50 WriteSize выполняет роль семафора между моделью и сервисом в части передачи данных модели
  union {
    unsigned int PacketCount;             // 54 Счетчик пакетов, отправленных сервисом из общей памяти модели
    unsigned int SynchGroup;              // 54 Номер группы синхронизации моделиb (унификация со структурой РСК)
  };
  unsigned int Reserve1;                  // 58
} TModelHeader;                           //Всего 62 байт
#endif

#ifndef com_funcsH
// Общая область памяти для обмена данными между моделями оборудования.
typedef struct {
  TModelHeader ModelHeader;                         //Служебный заголовок
  char Data[MaxModelDataSize-sizeof(TModelHeader)]; //Область вывода данных модели по протоколу
} TCommonModel;
#endif
typedef TCommonModel *PCommonModel;
extern  TCommonModel *ModelMemory[MaxModelCount];   //Кросс-массив указателей на области памяти моделей

//Подключение к общей области памяти и получение указателей на буферы чтения и записи
bool MapCommonMemory  (char *ModelName,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf);
bool MapCommonMemory  (int ModelIndex,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf);
bool MapCommonMemory  (int Index,const char *MapName,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf);
bool MapCommonMemory  (const char *MapName,HANDLE *MapFile,TCommonModel **Buf, DWORD Access);
bool UnMapCommonMemory(HANDLE MapFile,TCommonModel *ReadBuf,TCommonModel *WriteBuf);
void FillLegacyCrossMemory(TCommonModel **ReadBuf,TCommonModel *ModuleMemory[],int MaxModuleCount);

#ifndef com_funcsH
//Создаем почтовое окно для обмена почтой между моделями
HWND CreateMailWindow(char *ModelName, HINSTANCE hInstance, WNDPROC WndProc);
//Разовая пересылка буфера данных с гарантией доставки от модели с именем FromModel для модели с именем ToModel
LRESULT SendModelMail(const char *pCommonMemoryName, char *FromModel, char *ToModel, void *ABuf, int ABufSize);
LRESULT SendModelMail(char *FromModel, char *ToModel, void *ABuf, int ABufSize);
// Функция обработки сообщения Windows-приложения для нормальной работы почты,
// если в приложении не вызван "Application->Run" и нет собственной обработки оконных сообщений
BOOL WINAPI ProcessMessages(HWND hMsgWnd=NULL);
#endif  // #ifndef com_funcsH

#pragma pack(pop)

#endif

