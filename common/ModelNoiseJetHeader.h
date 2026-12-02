/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: MoNoiseJetHeader.h                                                |
| Copyright (c) Russian Avionics, 2010                                         |
| ALL RIGHTS RESERVED                                                          |
/******************************************************************************/
/******************************************************************************|
| Су-27УБ                                                                      |
| Версия 30.10.09 - 18.02.10                                                   |
/******************************************************************************/
#ifndef ModelNoiseJetHeaderH
#define ModelNoiseJetHeaderH

#include "ModelCommonHeader.h"
#define MODEL_PERIOD_NOISEJET	100
#define CARTRIDGE_LTZH_MAX		60

#pragma pack(push,1)        //Выравнивание полей структур должно быть на 1 байт

#include "ModelCommonHeader.h"
#include "ModelRMIHeader.h"

#define PLAY     1
#define PAUSE    0

struct TModelNoiseJet{      //Область данных модели
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  double   Time			  					; // 62 Время текущее; ; ЧЧ:ММ:СС.000
  unsigned stnIndicationCartridgeLTZH_Count	; // 70 остаток патронов ЛТЦ (реальный - виртуальный)
  unsigned glnSeriesLTZH_Count              ; // 74 счетчик патронов в серии (используется для поджигания лампы "Отстрел ЛТЦ")
  unsigned FrameCount	  					; // 78
  unsigned char RunFiringLTZH				; // 82 признак необходимости отстрела ЛТЦ на визуализации

  unsigned IndicationDO_LTZH				; // 83
  int CartridgeLTZH_Count              ; // 87
  int CartridgeDO_Count                ; // 91
  union {
	struct {
		DWORD lmp_dojet				: 9; // 95-96 Лампы ОТСТРЕЛ ДО : 0x01 - 0x80
		DWORD lmp_ltcjet			: 9; // 96-97 Лампы ОТСТРЕЛ ЛТЦ : 0x01 - 0x80
	}; BYTE res49[4];
  };
  unsigned char RunFiringDO				; // 82 признак необходимости отстрела ДО на визуализации
};
#pragma pack(pop)
#endif
