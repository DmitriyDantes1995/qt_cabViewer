#ifndef ModelNavedHeaderH
#define ModelNavedHeaderH
                                                                             
#pragma pack(push,1)        //Выравнивание полей структур должно быть на 1 байт
#include "ModelCommonHeader.h"

struct TModelNaved{           //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (ModelCommonHeader.h)
  TModelHeader ModelHeader; //Обязательный заголовок
//Данные модели
//Разовые команды
union {
  struct {
    unsigned char RK_ZPS:1;        // ЗПС
    unsigned char RK_PPS:1;        // ППС
    unsigned char RK_Izl:1;        // Включение излучения
    unsigned char RK_V1:1;         // РК_В
    unsigned char RK_V2:1;         // резерв
    unsigned char RK_SN:1;         // резерв
    unsigned char RK_Left:1;       // Доворот влево
    unsigned char RK_Right:1;      // Доворот вправо

    unsigned char RK_Forw:1;       // Прямо по курсу
    unsigned char RK_100:1;        // Дальность 100
    unsigned char RK_60:1;         // Дальность 60
    unsigned char RK_36:1;         // Дальность 36
    unsigned char RK_NL:1;         // резерв
    unsigned char RK_PN:1;         // Перенацеливание
    unsigned char RK_T:1;          // Возврат на аэродром
    unsigned char RK_F:1;          // Форсаж

    unsigned char RK_ReadyNaved:1; // Готовность наведения
    unsigned char Sound_Vzm:1;         // Звук "Взаимодействие"
    unsigned char FormShow:1;      // Реакция на признак видимости формы Наведения от РМИ.
    unsigned char Vis_Phi:1;         // Видимость Phi
    unsigned char Vis_H:1;           // Видимость H
    unsigned char Vis_V:1;           // Видимость V
    unsigned char Vis_L:1;           // Видимость L
    unsigned char Sound_F:1;         // Звук "Форсаж"
  }; BYTE RK[3];
};
//Параметры:
  float Phi_zad;      // Курс заданный, град.
  float H_zad;          // Высота заданная, м
  float V_zad;        // Скорость заданная, км/ч
  float V_l;          // Скорость сближения с целью, км/ч
  float B;            // Азимут цели, град.
  float E;            // Угол места цели, град.
  float L;            // Дальность до цели, км
  unsigned char lmp_aimwave;      // Волна инд.
  unsigned char lmp_aimcode;      // Шифр инд.
	unsigned char lmp_aimcarry;     // Разнос инд.
	union {
		struct {
			unsigned char lmp_aim_change_end	    : 1; // Лампа ПЕРЕХ. ОКОНЧ.
			unsigned char lmp_aim_test  			: 1; // Лампа ТЕСТ(КОНТР)
			unsigned char lmp_aimauto  		 	: 1; // Лампа АВТ.
			unsigned char lmp_aim_spk  		 	: 1; // Лампа РЕЖИМ СПК
			unsigned char lmp_aim_alm  		 	: 1; // Лампа РЕЖИМ АЛМ
		}; BYTE LMP;
	};
};
#pragma pack(pop)
#endif
