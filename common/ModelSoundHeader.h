#ifndef ModelSoundHeaderH
#define ModelSoundHeaderH

#include "ModelCommonHeader.h"

#pragma pack(push, 1)

#define MAX_CHAR_ABONENT_NAME   20
#define MAX_CHAR_BORTNAME        8

struct SOutParam
{
	  BYTE 		NUMBER_RI; 			// Номер СОБЫТИЯ которое проигрывает модель Sound (0 - готовность к воспроизведению события)
	  float		Freq1,Freq2;		// Частота 1, 2 радиостанций
	  float		Volume1,Volume2;	// Громкость 1, 2 радиостанций
	  union {
		struct {
			unsigned int BortNumTrue   : 1;	// Бит начала проигрыша сообщения : " БОРТ НОМЕР " + NUMBER_RI;
			unsigned int Radio1  	   : 1; // Тагента " РАДИО 1 "
			unsigned int Radio2  	   : 1; // Тагента " РАДИО 2 "
			unsigned int FormIsVisible : 1; // Состояние видимости формы
			unsigned int Extrennost	   : 1; // Выставляю бит экстренности, если принял бит экстренности от модели РИ
			unsigned int PSh1  		   : 1; // ПШ РС1
			unsigned int PSh2  		   : 1; // ПШ РС2
			unsigned int ri  		   : 1;	// Речевой информатор для Around
			//----------------------------------------------------------
			unsigned int signals	   : 1;	// Звуковая сигнализация для Around
			unsigned int RSMode1       : 3; // Режим работы 1-ой радиостанции
			unsigned int RSMode2       : 3; // Режим работы 2-ой радиостанции
			unsigned int RS1_rx        : 1; // RX 1-ой радиостанции
			//----------------------------------------------------------
			unsigned int RS2_rx        : 1; // RX 2-ой радиостанции
            unsigned int RI_Format     : 2; // Формат экстренного сообщения РИ : Msg-0,Msg_Num_Msg-1,Num_Msg_Num_Msg-2
			unsigned int lmp_rs2_tuning_1: 1;    // Лампа Настройка РС-2 (КВ) первая кабина
			unsigned int lmp_rs2_tuning_2: 1;    // Лампа Настройка РС-2 (КВ) вторая кабина
			unsigned int rk_b7_1_ind_off : 1; 	// РК Откл индикации пульта Б7-1
			unsigned int rk_b7_2_ind_off : 1; 	// РК Откл индикации пульта Б7-2
			unsigned int reserve       : 9;
		};
	   unsigned int RK;
	  };
	  char		name[MAX_CHAR_ABONENT_NAME];// Назначение проги
	  long		MicSens;			// Уровень записи микрофона
	  long		MicVolume;			// Уровень громкости микрофона
	  BYTE 		SAVE_NUMBER_RI; 	// Номер СОБЫТИЯ которое проигрывает модель Sound
	  long		MasterVolume;		// Главный уровень громкости
	  WORD		reserve_word;
	  WORD		nSendVoice;
	  BYTE     	RI_Lang; 			// Язык РИ
	  long		EngineVolume;		// Уровень громкости двигателей
      char      BortName[MAX_CHAR_BORTNAME];// Номер борта

	SOutParam(){memset(this,0,sizeof(SOutParam));};
};

struct TModelSound{ //Область данных модели. Размер области данных модели не может превышать MaxModelDataSize (RNCommonHeader.h)
	struct{
	  TModelHeader	ModelHeader; //Обязательный заголовок
	  SOutParam		FOutParam;
	}Out;
};

#pragma pack(pop)
#endif
