//******************************************************************************|
//| Project  : Aircraft training simulator                                      |
//| Software : Equipment models service RaNET                                   |
//| File Name: ModelSignTabHeader.h                                             |
//| Copyright (c) Russian Avionics, 2009                                        |
//| ALL RIGHTS RESERVED                                                         |
//|*****************************************************************************|
//| СТБП Су-27БМ	Модель ТАБЛО СИГНАЛИЗАЦИИ
//| Версия 31.07.09 - ...
//|*****************************************************************************/
#ifndef ModelSignTabHeaderH
#define ModelSignTabHeaderH

#include "ModelCommonHeader.h"
#include "..\\common\\controller.h"

#define MODEL_PERIOD_SIGNTAB	50
#define PLAY     1
#define PAUSE    0

#pragma pack(push,1)

#define ALL_FFFF   0x1FFFFFFFFFFFFFFL

struct TOUT_MODEL_SIGNTAB {
  double   Time           		 		 ; 			// 62 Время текущее; ; ЧЧ:ММ:СС.000
  // Перечень сигналов табло вводимых для Су-27БМ
	HARDWARE_INDICATORS1 indic1;
	HARDWARE_INDICATORS2 indic2;
  unsigned char PowerST:                1;			// 118 Питание Табло Сигнализации (соответствует Питанию Борта)
  unsigned char IndicST:                1;			// 118 Индикация признака Смотри Табло
  unsigned char Reserv:                 6;			// 119
  unsigned FrameCount			         ;          // 121

};

struct TModelSignTab{       //Область данных модели
  TModelHeader ModelHeader; //Обязательный заголовок
  TOUT_MODEL_SIGNTAB Out;
};

#pragma pack(pop)
#endif


