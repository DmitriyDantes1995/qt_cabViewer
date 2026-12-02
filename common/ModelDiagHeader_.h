#ifndef ModelDiagHeaderH
#define ModelDiagHeaderH

#include "ModelCommonHeader.h"
#pragma pack (push, 1)

struct TModelDiag {          //Область данных модели
	TModelHeader ModelHeader; //Обязательный заголовок
	//Данные модели
	char FormVisible; //Главная форма показана = 1; не показана = 0
	char VSK; //Результаты встроенного самоконтроля: 0 - самоконтроль еще не закончен; 1 - без ошибок; 2 - ошибка; 3 - самоконтроль не начинался
	char OnPrivOnErr; // Неотключение привода по ошибке: 0-отключать, 1-не отключать
	char NumDU; // Номера датчиков усилия: биты 0-1 - ДУ тангажа, 2-3 - ДУ крена
};
#pragma pack (pop)
#endif
