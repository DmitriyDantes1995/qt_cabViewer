#ifndef ModelSimConnectHeaderH
#define ModelSimConnectHeaderH

#include "ModelTargetHeader.h"

#define MAX_ALIEN_SIM	5

#pragma pack(push,1)        //Выравнивание полей структур должно быть на 1 байт

struct TFromSUO{
	int		    	N_Cxx[12];		// Количество НРС на подвеске
	short	   		N_NO;			// Количество патронов
	short	    	Cod_AB;			// Код подвешенных АБ
	unsigned int	SUOoutRA[12];	// Структура в формате РА для моделей (реагирует на выкл СУО)
};                                  //TPodvState(Львов) CRK_SUO(Алжир)
union TFromLocator{
	struct{
		BYTE izluchebie		:1, //цель излучает(РЛ,изл)
			soprovojdenie:1; //обзор/сопровождение
	};
	BYTE	all;
};

struct	TActiveTarget{
	TFromSUO	SUO;
	int  nBort;	// номер борта
	BYTE nTarget, //номер цели, по которой стреляем
			 GosP;	  //гос принадлежность
	TFromLocator fromLocator;
};

struct TModelSimConnect{
	TModelHeader ModelHeader; //Обязательный заголовок
	unsigned char RML_MoveState	,
				  VRML_MoveState;
	CTarget			Trgt[MAX_ALIEN_SIM*2]; 	// Список информации о 10-ти целях
	TActiveTarget	TrgtAd[MAX_ALIEN_SIM*2];//(5 пар(РМЛ и ВРМЛ от других тренажеров)

	DWORD AlienSimCnt[MAX_ALIEN_SIM];
};
#pragma pack(pop)
#endif
