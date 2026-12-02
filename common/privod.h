//----------------------------------------------------------------------------------
#ifndef PRIVOD_H_INCLUDED
#define PRIVOD_H_INCLUDED
//----------------------------------------------------------------------------------
#include <sys/types.h>
//----------------------------------------------------------------------------------
#define TIMER_FREQ 	512 // Рабчая частота программы
#define PRIV_SCHED	15
#define PROG_NAME	"PRIVODSU27"
#define PRIV_SHARED	"Privod_Mem"
#define UST_DATA	"PrivodUst.dat"
#define CONST_DATA	"PrivodSU27Const.dat"
//----------------------------------------------------------------------------------
//----------------------------------------------------------------------------------
#if __WATCOMC__ > 1000
 #pragma pack(__push,1)
#else
 #pragma pack( push, 1 )
#endif // #if __WATCOMC__ > 1000

typedef struct {
  struct {
	union {
      struct {
		unsigned long int RK_Trim_Tng	   : 2;	// Разовые команы триммера тангаж 0 - нейтраль, 1 - вниз, 2  - вверх
		unsigned long int RK_Trim_Krn	   : 2;	// Разовые команы триммера тангаж 0 - нейтраль, 1 - влево, 2  вправо
		unsigned long int RK_Trim_Napr     : 2; 	// Разовые команы триммера педалей 0 - нейтраль, 1 - влево, 2 - вправо
		unsigned long int RK_SAU		   : 1;	// Разовая команда САУ включена
		unsigned long int RK_GearOn	       : 1;	// Шасси выпущены
		unsigned long int RK_Ust		   : 1;	// РК Юстировка РУС
		unsigned long int RK_Stop	       : 1;	// Остановить приводы
		unsigned long int RK_NULL		   : 1;	// Установить приводы в нулевое положение
		unsigned long int RK_MIN		   : 1;	// Устаноаить привода в минимум
		unsigned long int RK_MAX		   : 1;	// Устаноаить привода в максимум
		unsigned long int RK_TrimTngFail   : 2; // Отказ тримера тангажа (0 - нет, 1 - пассивный, 2 - вверх, 3 - вниз)
		unsigned long int RK_TrimKrnFail   : 2; // Отказ тримера крена (0 - нет, 1 - пассивный, 2 - влево, 3 - вправо)
		unsigned long int RK_TrimRnFail    : 2; // Отказ тримера педалей (0 - нет, 1 - пассивный, 2 - влево, 3 - вправо)
		unsigned long int RK_TakeOnTakeOff : 1; // Взлетно-посадочный режим
		};
	  unsigned long int	RK;
	  };
	float	            SAU_X_MET[3];	// Положение триммеров из САУ в миллиметрах хода РУС
	float 	            Alfa; 			// Угол атаки в градусах
	float 	            X_SOS;			// В миллиметрах хода РУС
    unsigned short int  Stab_L, Stab_R; // Полжение стабилизатора левого, правого для Вовика ( выходные каналы 4, 5 )
    float               XZ[6];          // Резерв
	} In;// Size struct 52 BYTE : DO NOT CHANGE IT !!!
  struct {

	unsigned short FrameCountSUZDir;
	unsigned short X_RUS_INT[3];        // Положение органов 0-65535
										// [ 0 ]Датчик положения РУС по тангажу: 0 - 65535 (0 - пикирование 0xffff - кабрирование)
										// [ 1 ]Датчик положения РУС по крену: 0 - 65535 (0 - ручка влево  0xffff - ручка вправо)
										// [ 2 ]Датчик положения педалей:  0 - 65535 (0 - левая педаль до упора,0xffff - правая педаль до упора)
	unsigned short X_MET_INT[3]; 		// Положение триммеров 0-65535
										// [ 0 ]Датчик положения триммера танга (АЦП)   0 - 65535 (0 - ручка вперед, 0xffff - ручка назад)
										// [ 1 ]Датчик положения триммера крена (АЦП)  0 - 65535 (0xffff - ручка влево, 0 - ручка вправо)
										// [ 2 ]Датчик положения триммера курса (АЦП)  0 - 65535 (0 - левая педаль вперед,0xffff - правая педаль вперед)
	union {
	  struct {
		unsigned short I_Tng1	: 1;	// Исправность привода 1 по тангажу
		unsigned short I_Krn1	: 1;	// Исправность привода 1 по крену
		unsigned short I_Kur1	: 1;	// Исправность привода 1 педалей
		unsigned short I_Tng2	: 1;	// Исправность привода 2 по тангажу
		unsigned short I_Krn2	: 1;	// Исправность привода 2 по крену
		unsigned short I_Kur2	: 1;	// Исправность привода 2 педалей
		unsigned short I_Vop	: 1;	// Исправность опорного напряжения
		unsigned short PR_Ust	: 1;	// Выполняется юстировка
		};
	  unsigned short i;
	  };
	float			P_RUS[3];			// Усилия
	float			X_Priv[3][2];		// Текущее положение приводов
	float			X_Priv_Zad[3];		// Заданное положение приводов
	float			X_RUS[3];			// Положение органов управления в миллиметрах хода
	float			X_MET[3]; 			// Положение триммеров в миллиметрах хода
	} Out;
  } PRIV_Data_t;

//----------------------------------------------------------------------------------
//----------------------------------------------------------------------------------
#ifdef	DEFINE_MESSAGES
#include "privkoef.h"
#define	PRIVOD_SET		    0x0A01
#define	PRIVOD_SETDEF	    0x0A02
#define	PRIVOD_GET		    0x0A03
#define	PRIVOD_SAVE		    0x0A04
#define	PRIVOD_READ		    0x0A05
#define	PRIVOD_WORK		    0x0A06
#define	PRIVOD_UST		    0x0A07
#define	PRIVOD_MAX		    0x0A08
#define	PRIVOD_MIN		    0x0A09
#define	PRIVOD_NULL		    0x0A0A
#define	PRIVOD_SOK		    0x0A0B
#define	PRIVOD_SOK_END	    0x0A0C
#define	PRIVOD_GET_DATA	    0x0A0D
#define	PRIVOD_SET_INPUT	0x0A0E
typedef struct {
	union {
		msg_t	type;
		msg_t	status;
		};
	union {
        Priv_Koef_t	Data;
        PRIV_Data_t SharedData;
        };
	} Priv_Msg_t;
#endif // DEFINE_MESSAGES
#if __WATCOMC__ > 1000
 #pragma pack(__pop)
#else
 #pragma pack( pop )
#endif // __WATCOMC__ > 1000
#endif // PRIVOD_H_INCLUDED
//----------------------------------------------------------------------------------
//----------------------------------------------------------------------------------
