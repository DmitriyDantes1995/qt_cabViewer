#ifndef ModelSPOHeaderH
#define ModelSPOHeaderH

#include "ModelCommonHeader.h"
#pragma pack (push, 1)
struct TModelSPO           //Область данных модели
{
  TModelHeader ModelHeader; //Обязательный заголовок
  //Данные модели
  //...
  union
  {
	struct
	{
		unsigned lmp_spo10masterlh : 1;	// Лампа 10° левого сектора шкалы пеленга
		unsigned lmp_spo30masterlh : 1;	// Лампа 30° левого сектора шкалы пеленга
		unsigned lmp_spo50masterlh : 1;	// Лампа 50° левого сектора шкалы пеленга
		unsigned lmp_spo90masterlh : 1;	// Лампа 90° левого сектора шкалы пеленга
		unsigned lmp_spo10masterrh : 1;	// Лампа 10° правого сектора шкалы пеленга
		unsigned lmp_spo30masterrh : 1;	// Лампа 30° правого сектора шкалы пеленга
		unsigned lmp_spo50masterrh : 1;	// Лампа 50° правого сектора шкалы пеленга
		unsigned lmp_spo90masterrh : 1;	// Лампа 90° правого сектора шкалы пеленга

		unsigned lmp_spo10lh : 1;		// Лампа соответствующая 10° левого сектора шкалы пеленга
		unsigned lmp_spo30lh : 1;		// Лампа соответствующая 30° левого сектора шкалы пеленга
		unsigned lmp_spo50lh : 1;		// Лампа соответствующая 50° левого сектора шкалы пеленга
		unsigned lmp_spo90lh : 1;		// Лампа соответствующая 90° левого сектора шкалы пеленга
		unsigned lmp_spo10rh : 1;		// Лампа соответствующая 10° правого сектора шкалы пеленга
		unsigned lmp_spo30rh : 1;		// Лампа соответствующая 30° правого сектора шкалы пеленга
		unsigned lmp_spo50rh : 1;		// Лампа соответствующая 50° правого сектора шкалы пеленга
		unsigned lmp_spo90rh : 1;		// Лампа соответствующая 90° правого сектора шкалы пеленга

		unsigned lmp_spook : 1;	        // Лампа исправности
		unsigned lmp_spotop : 1;        // Лампа 'В'
		unsigned lmp_spobottom : 1;     // Лампа 'Н'
		unsigned lmp_spolockon : 4;     // Лампы Захват : 1-1ая лампа, 2-2ая лампа, 4-3я лампа, 8-4ая лампа
		unsigned lmp_sporearmasterlh : 1;// Лампа заднего левого сектора шкалы главного пеленга

		unsigned lmp_sporearmasterrh : 1;// Лампа заднего правого сектора шкалы главного пеленга
		unsigned lmp_sporearlh : 1;     // Лампа заднего левого сектора шкалы пеленга
		unsigned lmp_sporearrh : 1;     // Лампа заднего правого сектора шкалы пеленга
		unsigned lmp_spomasterp : 1;    // Лампа 'П'
		unsigned lmp_spomasterz : 1;    // Лампа 'З'
		unsigned lmp_spomasterx : 1;    // Лампа 'Х'
		unsigned lmp_spomasterh : 1;    // Лампа 'Н'
		unsigned lmp_spomasterf : 1;    // Лампа 'F'

		unsigned lmp_spomasterc : 1;    // Лампа 'C'
		unsigned lmp_spop : 1;          // Лампа соответствующая 'П'
		unsigned lmp_spoz : 1;          // Лампа соответствующая 'З'
		unsigned lmp_spox : 1;          // Лампа соответствующая 'Х'
		unsigned lmp_spoh : 1;          // Лампа соответствующая 'Н'
		unsigned lmp_spof : 1;          // Лампа соответствующая 'F'
		unsigned lmp_spoc : 1;          // Лампа соответствующая 'C'
		unsigned lmp_sposoundoff : 1;   // Лампа Звук откл

		unsigned lmp_spoppower : 4;     // Лампы шкалы мощности : 0-откл, 1-1ая лампа, ..., 15-15ая
		unsigned lmp_spomasterpos : 1;  // Лампа Позиция главной РЛС
		unsigned SoundSPO : 3;          // РК Звук СПО 0й бит - наземные РЛС "обзор"
	   BYTE lmp_sat_fail  :  1; // Индикатор САТЕЛЛИТ ОТКАЗ
	   BYTE lmp_sat_work  :  1; // Индикатор САТЕЛЛИТ РАБОТА
	   BYTE reslmp        : 6 ; // резерв для выравнивания.
	   WORD lmp_pps_left  ; // Индикатор облучения ППС слева  0р-9р САТЕЛЛИТ
	   WORD lmp_pps_right ; // Индикатор облучения ППС справа 0р-9р САТЕЛЛИТ
	   WORD lmp_zps_left  ; // Индикатор облучения ЗПС слева  0р-9р САТЕЛЛИТ
	   WORD lmp_zps_right ; // Индикатор облучения ЗПС справа 0р-9р САТЕЛЛИТ																//             1й бит - РЛС в режиме "сопровождение"
																		//             2й бит - РЛС "Найк-Геркулес в режиме "сопровождение"
	} Out;
	char a[8+9];
  };
  unsigned TargAvailHit; // Каждый бит - возможность цели поразить самолет


  };
#pragma pack (pop)
#endif
