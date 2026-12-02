/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelSuvVPHeader.h                                                |
| Copyright (c) Russian Avionics, 2006                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************/
#ifndef ModelSuvVPHeaderH
#define ModelSuvVPHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push,1)

// ВСЕ УГЛЫ В ГРАДУСАХ !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

struct TModelSuvVP{
	TModelHeader ModelHeader; //Обязательный заголовок
	//Данные модели
	short  RejM1;		// Режим ( был в линии М1 адр 060 )
	float  Dc;    		// Дльность до цели наклонная текущая
	float  Dcz;    		// Дальность до цели по земле текущая
	float  DcV;	  		// Дальность до цели при визуальной коррекции (для лазерных, M1 0101)
	float  Ac;    		// Пеленг линии визирования
	float  Ac_cv; 		// Приведеный Ас в связанной СК (для лазерных) ( M1 0057 )
	float  AcV;	  		// Пеленг цели при визуальной коррекции (для лазерных, M1 0102)
	float  Xm, Ym; 		// Азимут и Угол места прицельной марки
	float  Xc, Yc; 		// Координата подвижного перекрестия
	float  Dmin;  		// Дальность до цели минимальная
	float  Dmax;  		// Дальность до цели максимальная
	float  Psimax; 		// Полуширина допустимой зоны
	float  Huv;			// Высота увода для НУО
	float  A;			// Относ АБ
	float  Tost;		// T оставшееся АБ до сброса, ТВ до Dmin
	float  Duv;			// Дальность увода для НУО
	float  Duv_p;		// Дальность увода плоская для НУО
	float  Dmin_p;		// Дальность до цели минимальная плоская для АБ
	float  Fig_ab;		// Угловой промах для АБ ( M1, 0036 )
	float  Hzad_ab;		// Высота заданная для АБ ( M1, 0050 )
	float  Hca;			// Высота цель-аэродром
	float  dZ;			// Боковой промах АБ при навигационном наведении
	float  dHab;		// Директорный индекс по высоте для АБ (dB)
	float  GamZ;		// Крен заданный для АБ
	float  PsiZ;		// Курс заданный для АБ
	float  Zcv, Ycv;   	// Связанные координаты к которым притягиваем голову УО
	float  Wg[4]; 		// Управление ТВГСН по горизонтали на 3, 1, 2, 4-ю подвески
	float  Wv[4]; 		// Управление ТВГСН по вертикали на 3, 1, 2, 4-ю  подвески
	short  Np_tv;		// Активная точка ТВ оружия
	short  nKv;   		// Номер квадранта при подсканировании лазерной головой
	short  Kabina;
	long   M1W341;		// Слово 0341 из М1 (всякие ограничения)
	bool   NSX_KL[6]; 	// Признаки несхода КАБ-Л

	// РАЗОВЫЕ КОМАНДЫ
	union {
		int	i[2];
		struct {
		   unsigned int Zona    : 1; // Звук"Зона"
		   unsigned int Dr      : 1; // Др
		   //unsigned int DrI     : 1; // Др  на индикацию
		   unsigned int Otv     : 1; // Отворот
		   unsigned int du    	: 1; // Признак директорного управления АБ
		   unsigned int Hop   	: 1; // Признак H опасная для НУО
		   //unsigned int hiden 	: 1; // Невидимая зона АБ
		   unsigned int zd      : 1; // Запоминание дрейфа
		   unsigned int vvod    : 1; // Ввод оперативной цели
		   unsigned int vk      : 1; // Визуальная коррекция лазерных ракет
		   unsigned int cu      : 1; // Целеуказание от навигации
		   unsigned int pks     : 1; // rej == 4
		   unsigned int stb     : 1; // rej == 3
		   //unsigned int etc     : 1; // эталон цели
		   unsigned int Ust		: 1; // Юстировка
		   unsigned int ObnU	: 1; // Обнуление юстировки
		   unsigned int zad3mI	: 1; // Задержка 3 минуты на индикацию
		   unsigned int zad3m	: 1; // Задержка 3 минуты СУО
		   unsigned int ASB     : 1; // Автосброс
		   unsigned int Podg    : 1; // Подготовка
		   unsigned int Gorka   : 1; // Горка СУО
		   unsigned int GorkaI  : 1; // Горка на индикацию
		   unsigned int NavNI	: 1; // Навигационное наведение на индикацию
		   unsigned int Nal21	: 1; // Признак наличия Л-150.21
		   unsigned int Razar   : 1; // РАЗАР/АТАКА
		   unsigned int Cell    : 1; // ЦЕЛЬ
		   unsigned int RZ      : 1; // РЗ
		   unsigned int Delit   : 1; // Подключение Делителя
		   unsigned int OtklDn  : 1; // Откл ДН
		   unsigned int Fk      : 1; // Малое поле
		   unsigned int NoFk    : 1; // Отключение управления фокусом ( 1-отключить, на БРК нужно выдать 0 !!!! )
		   unsigned int FkB     : 1; // Разрешение управления фокусом ( 1-можно )
		   unsigned int CMD     : 1; // Цель морская, дальняя
		   unsigned int Old63   : 1; // Признак завершения работы с 63хх
		   //unsigned int RekPz	: 1; // Рекомендация ПЗ
		   unsigned int ocu1    : 1; // ОЦУ для лазерных ракет
		   unsigned int ocu2    : 1;
		   unsigned int ocu3    : 1;
		   unsigned int ocu4    : 1;
		   unsigned int UseLD	: 1; // Использовать Лазерный Дальномер
		   unsigned int LdDost	: 1; // Дальность от Лазерного дальномера достоверна
		   unsigned int L150OC	: 1; // ОС для Л150
		   unsigned int L150PC	: 1; // ПС для Л150
		   unsigned int L150SbrL: 1; // Сброс захвата левых для Л150
		   unsigned int L150SbrR: 1; // Сброс захвата правых для Л150
		   unsigned int L150SvdL: 1; // Сведение левых для Л150
		   unsigned int L150SvdR: 1; // Сведение правых для Л150
		   unsigned int L150B3TP: 1; // Выбор  3 т.п. для Л150
		   unsigned int L150B4TP: 1; // Выбор  4 т.п. для Л150
		   unsigned int L150B9TP: 1; // Выбор  9 т.п. для Л150
		   unsigned int L150B10TP:1; // Выбор 10 т.п. для Л150
		   unsigned int L150BAVT: 1; // Автомат для Л150
		   //unsigned int ITO		: 1; // Индикация Тактической Обстановки
		   } RK;
		};
	unsigned int	M1W60, M1W64, M1W135, RejUO;
  };
#pragma pack(pop)
#endif

