/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelSUVHeader.h                                                  |
| Copyright (c) Russian Avionics, 2006 - 2008                                  |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************/
#ifndef ModelSUVHeaderH
#define ModelSUVHeaderH
/******************************************************************************/
#define ModelSUV_MAX_N_PODV	10
#define ModelSUV_USE_L150
#define ModelSUV_USE_UOVP
/******************************************************************************/
#include "ModelCommonHeader.h"
#ifdef ModelSUV_USE_L150
#include "ModelSUVL150.h"
#endif
#ifdef ModelSUV_USE_UOVP
#include "ModelSUVUOVP.h"
#endif
#pragma pack(push, 1)
/******************************************************************************/
union TPodvState { // Состояние подвески
	unsigned long	l;
	struct {
		unsigned int Adr     : 8;	//	Адрес в линии 9А
		unsigned int Code    : 6;	//  Код Оружия
		unsigned int NSx     : 1;	//  Несход
		unsigned int Vib     : 1;	//  Выбор
		unsigned int Vnesh   : 1;	//  Внешний
		unsigned int ISuo    : 1;   //  Исправность СУО
		unsigned int IBSF    : 1;   //  Исправность БСФ
		unsigned int ICv     : 1;   //  Исправность Связи
		unsigned int PR      : 1;   //  Пуск Разрешон
		unsigned int PodgR   : 1;   //  Подготовка Ручная
		unsigned int         : 1;   //
		unsigned int Glavn   : 1;   //  Главный
		unsigned int Nab     : 3;   //  Число АБ на МБД
		unsigned int ZG      : 1;   //  Захват ГСН
		unsigned int Nal     : 1;   //  Наличие
		unsigned int OtkTP   : 1;   //  Отказ Т.П.
		unsigned int Nal2AB  : 1;   //  Наличие АБ на втором замке тандема
		unsigned int Par     : 1;   //  Чётность линии 9А
		};
	};
/******************************************************************************/
union TWordSuvPI { // Бленкера пульта ПИ-10П
	unsigned long l;
	struct {
		unsigned int    Nal     : 10;	// Бленкера Наличие
		unsigned int    Got     : 10;	// Бленкера Готовность
		unsigned int    Vzrv    :  1;	// Бленкер Взрыв
		unsigned int    Fiks    :  1;
		unsigned int    BCxx0   :  1;	// Бленкер Блоки НРС пусты
		} ;
	} ;
/******************************************************************************/
// Значения бленкеров "Работа", "Резерв1" и "Резерв2"
#define ModelSuvPVI_AB   0x01	// АБ
#define ModelSuvPVI_URS  0x03   // Управляемые ракеты средней дальности
#define ModelSuvPVI_NRS  0x02   // НРС
#define ModelSuvPVI_URD  0x06   // Управляемые ракеты большой дальности
#define ModelSuvPVI_URB  0x0C   // Управляемые ракеты малой дальности
#define ModelSuvPVI_KMG  0x05   // КМГУ
#define ModelSuvPVI_ZBR  0x11   // Зебра
//------------------------------------------------------------------------------
union TWordSuvPVI { // Бленкера пульта ПВИ-10П
	unsigned long l;
	struct {
		unsigned int    Rab     :  5;	// Бленкер Работа
		unsigned int    Rez1    :  5;   // Бленкер Резерв1
		unsigned int    Rez2    :  5;   // Бленкер Резерв2
		unsigned int    Vpu     :  5;   // Бленкер Остаток ВПУ :
		// Остаток больше 125 - 0x02, больше 100 - 0x06, больше 75 - 0x04, больше 50 - 0x0C, больше 40 - 0x08,
		//         больше 30 - 0x09, больше 20 - 0x10, больше 10 - 0x11, больше 0 - 0x03, зебра - 0x01.
	   	};
	};
/******************************************************************************/
struct TModelSUV {
  TModelHeader ModelHeader; 				// Обязательный заголовок
  TPodvState   Line9A[ModelSUV_MAX_N_PODV]; // Линия 9А
  TPodvState   Line9Aconst[ModelSUV_MAX_N_PODV]; // Копия линии 9А (не зависит от включения СУО)
  short		   N_Cxx[ModelSUV_MAX_N_PODV]; 	// Количество НРС на подвеске
  short		   N_AB[ModelSUV_MAX_N_PODV]; 	// Количество АБ на подвеске
  short		   N_BFK[ModelSUV_MAX_N_PODV]; 	// Количество БФК в КМГ_У
  short		   N_NO;						// Количество патронов
  TWordSuvPI   wPI_10P;                     // Слово пульта ПИ-10П
  TWordSuvPVI  wPVI_10P;                    // Слово пульта ПВИ-10П
  short		   Cod_AB;						// Код подвешенных АБ
  short		   Cod_KMGU;					// Код БФК в КМГ_У
  int		   Hca;							// Высота цель-аэродром
  bool		   SetVisible;					// Видимость формы подвесок
  #ifdef ModelSUV_USE_L150
  TOutL150	   L150;                    	// Выход модели Л150
  #endif
  #ifdef ModelSUV_USE_UOVP
  TOutUOVP	   UOVP;                    	// Выход модели УО ВП
  #endif
  char		   EndData;						// Конец данных для обмена
  bool		   ViewSet;						// Признак видимости/невидимости панели подвесок
  bool		   ActivSet;					// Разрешить управление от панели подвесок
  bool		   ViewUpr;						// Признак видимости/невидимости панели управления
  bool		   AllwaysON;					// Включить СУВ независимо от кабины
  bool		   GearAllwaysOff;				// Имитация уборки шасси
  };
/******************************************************************************/
#pragma pack(pop)
#endif
