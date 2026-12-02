//******************************************************************************|
//| Project  : Aircraft training simulator                                      |
//| Software : Equipment models service RaNET                                   |
//| File Name: ModelEkranHeader.h                                                 |
//| Copyright (c) Russian Avionics, 2009                                        |
//| ALL RIGHTS RESERVED                                                         |
//|*****************************************************************************|
//| СТБП Су-27БМ	Модель системы ЭКРАН-13М
//| Версия 09.07.09 - ...
//|*****************************************************************************/

#ifndef ModelEkranHeaderH
#define ModelEkranHeaderH

#include "ModelCommonHeader.h"

#define MODEL_PERIOD_EKRAN	50
#define PLAY     1
#define PAUSE    0

#pragma pack(push,1)

struct TOUT_MODEL_EKRAN {
  //Данные модели
  double   Time           		 ; // 62 Время текущее; ; ЧЧ:ММ:СС.000
  unsigned NUMBER_EVENTS		 ; // 70 Количество одновременно существующих событий модели "Экрана"
  unsigned hyper ModelEkranData  ; // 74 Комплексное слово признаков модели "Экран"
  unsigned OutModelEkran		 ; // 82 Выходное слово модели "Экран" (в соотв. со старыми протоколами RK05)
  union {
	struct{
		unsigned PowerEkran: 	 		1; // 86 0 Признак включения модели "Экрана"
		unsigned PContr:		 		1; // 86 1 Признак "Полетный контроль"
		unsigned EkranGoden:	 		1; // 86 2 Признак "Экран Годен"
		unsigned Memory:		 		1; // 86 3 Признак режима "Память" модели "Экран"
		unsigned Ochered:		 		1; // 86 4 Признак режима "Очередь"модели "Экран"
		unsigned Samokontrol:	 		1; // 86 5 Признак режима "Самоконтроль" модели "Экран"
	};
	unsigned a;
  };
  unsigned FrameCount			 ; // 90
char ekran_str1[8];
char ekran_str2[8];
char ekran_str3[8];
char ekran_str4[8];
char ekran_str5[8];
char ekran_str6[8];



 };

struct TModelEkran{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок  42
  TOUT_MODEL_EKRAN Out;
};
#pragma pack(pop)
#endif
