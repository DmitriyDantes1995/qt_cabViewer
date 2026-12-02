#ifndef ModelARKHeaderH
#define ModelARKHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

struct TModelARK{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  double ARK_Crs;		// Выходной курс АРК [ градусы ]				 // 62-00
  double ARK_Rng;		// Выходная дальность АРК [ километры ]		// 70-00
  char	 ARK_Call[2];   // Выходные позывные АРК [ буквы ]             // 78-00
  unsigned short ARK_Call_Cnt; // Кол-во букв           				// 80-00
  BYTE ARK_True;		// Признак иститинности						  // 82-00
  BYTE	 RM_Inner;		// Признак Ближний/Дальний (true = Ближний)	   // 83-00
  float Cur_Freq;       // Частота рабочего канала АРК				   // 84-00

  unsigned short ARK_Type[8]; // Не назначен/Аэродромный/Отдельно-стоящий = 0/1/2 //
  float Freq[8][2];		// Частоты каналов	[№ маяка - 1][Ближ/Дальн]

  double RM_Lat[8][2]; //	138-00	Входные координаты приводов ( Широта ) [№ маяка - 1][Ближ/Дальн], Дальн = 0/Ближн = 1;
  double RM_Lon[8][2]; // 178-00 Входные координаты приводов ( Долгота ) [№ маяка - 1][Ближ/Дальн], Дальн = 0/Ближн = 1;

  char RM_Call[8][2][5];	// Позывные приводов [№канала][Ближ/Дальн][№ символа позывного]
  BYTE REC_Found[8];

  BYTE Inv_Crs; 	// Признак обратного курса

  BYTE Init;
  BYTE BaseReq;		// Запрос базы
  BYTE InitReq;		// Запрос параметров инициализации

  double Cur_Lat;
  double Cur_Lon;
  double Cur_H;
  float Ind_Freq; //Freq[8][2] *10. 150-1750 кНz'// для индикации на пульте ПН.
};
typedef TModelARK TModelADF;

#pragma pack(pop)
#endif
