//---------------------------------------------------------------------------

#ifndef TargetsConfigH
#define TargetsConfigH

#include <stdio.h>
#include <string.h>
#include <map>
//---------------------------------------------------------------------------
// вид цели
//---------------------------------------------------------------------------
enum TTargetMode {
	tgtModeAir     = 1, // воздушная
	tgtModeMarine  = 2, // морская
	tgtModeGround  = 3, // наземная
	tgtModeUnknown = 0
};
//---------------------------------------------------------------------------
// класс цели
//---------------------------------------------------------------------------
enum TTargetClass {
	tgtClassAircraft   = 1, // самолет
	tgtClassHelicopter = 2, // вертолет
	tgtClassShip       = 3, // корабль
	tgtClassMobile     = 4, // подвижный наземный объект
	tgtClassStatic     = 5, // неподвижный наземный объект
	tgtClassMissile    = 6, // ракета
	tgtClassUnknown    = 0
};
//---------------------------------------------------------------------------
// подкласс цели
//---------------------------------------------------------------------------
enum TTargetSubClass {
	tgtSubClassTransport        =  1, // транспортный самолет
	tgtSubClassAttack           =  2, // штурмовик
	tgtSubClassInterceptor      =  3, // перехватчик
	tgtSubClassFighter          =  4, // истребитель
	tgtSubClassTraining         =  5, // учебно-тренировочный самолет
	tgtSubClassRefuellingTanker =  6, // самолет-заправщик
	tgtSubClassFighterBomber    =  7, // истребитель-бомбардировщик
	tgtSubClassStrategicBomber  =  8, // страдегический бомбардировщик
	tgtSubClassUtility          =  9, // общего назначения
	tgtSubClassCivilUtility     = 10, // гражданский общего назначения
	tgtSubClassWideBodyJet      = 11, // широкофюзеляжный лайнер
	tgtSubClassNarrowBodyJet    = 12, // узкофюзеляжный лайнер
	tgtSubClassBusinessJet      = 13, // бизнес лайнер
	tgtSubClassUAV              = 14, // БПЛА
	tgtSubClassAWACS            = 15, // AWACS
	tgtSubClassDestroyer        = 16, // эсминец
	tgtSubClassTanker           = 17, // танкер
	tgtSubClassAircraftCarrier  = 18, // авианосец
	tgtSubClassCruiser          = 19, // крейсер
	tgtSubClassCorvette         = 20, // корвет
	tgtSubClassIFV              = 21, // боевая машина пехоты
	tgtSubClassSAM              = 22, // зенитно ракетный комплекс
	tgtSubClassTank             = 23, // танк
	tgtSubClassCruiseMissile    = 24, // крылатая ракета
	tgtSubClassAAMissile        = 25, // ракета "воздух-воздух"
	tgtSubClassASMissile        = 26, // ракета "воздух-поверхность"
	tgtSubClassSAMissile        = 27, // ракета "поверхность-воздух"
	tgtSubClassUnknown          = 0
};
//---------------------------------------------------------------------------
// размер цели
//---------------------------------------------------------------------------
enum TTargetSize {
	tgtSizeSmall   = 1, // маленькая
	tgtSizeMedium  = 2, // средняя
	tgtSizeBig     = 3, // большая
	tgtSizeUnknown = 0
};
//---------------------------------------------------------------------------
// тип двигателей
//---------------------------------------------------------------------------
enum TTargetEngineType {
	tgtEngineTypeTurbofan   = 1, // турбовентиляторный двигатель
	tgtEngineTypeTurboshaft = 2, // газотурбинный двигатель
	tgtEngineTypeTurbojet   = 3, // турбореактивный двигатель
	tgtEngineTypeProp       = 4, // винтовой двигатель
	tgtEngineTypeTurboprop  = 5, // турбовинтовой двигатель
	tgtEngineTypeUnkonwn    = 0
};
//---------------------------------------------------------------------------
// скоростные характеристики цели
//---------------------------------------------------------------------------
enum TTargetVelocityType {
	tgtVelocityTypeLow    = 1, // низкоскоростная
	tgtVelocityTypeMedium = 2, // среднескоростная
	tgtVelocityTypeHight  = 3, // высокоскоростная
};
//---------------------------------------------------------------------------
// вид излучения для индикации в СПО (Станция предупреждения об облучении)
//---------------------------------------------------------------------------
enum TTargetIrradType {
	tgtIrradTypeP  = 1,
	tgtIrradTypeZ  = 2,
	tgtIrradTypeX  = 3,
	tgtIrradTypeH  = 4,
	tgtIrradTypeF  = 5,
	tgtIrradTypeC  = 6,
	tgtIrradTypeNo = 0
};
//---------------------------------------------------------------------------
// параметры цели
//---------------------------------------------------------------------------
struct TTargetDescription
{
	wchar_t name[128]; // название
	wchar_t short_name[64]; // короткое название, "псевдоним"
	unsigned int typeId; // идентификатор - unType
	TTargetMode mode; // вид цели
	TTargetClass Class; // класс цели
	TTargetSubClass subClass; // подкласс цели
	TTargetEngineType engineType; // тип двигателей
	TTargetSize size; // размер
	double RCS; // Эффективная площадь рассеяния (Radar cross-section)
	int radarPortrait; // радиолокационный портрет цели
	TTargetIrradType IrradiationType; // вид излучения от цели для индикации в СПО (Станция предупреждения об облучении самолёта)
	TTargetVelocityType velocityType; // скоростные характеристики
	int mapSymbolId; // идентификатор символа для отображения на карте (контур/вид/эмблема объекта)
	struct { // параметры модели движения
		double		K_gam;
		double		K_tet;
		double		K_psi;
		double		GamMax;
		double VMax;		// Максимально допустимая приборная скорость (м/с).
		double VMin;		// Минимально допустимая приборная скорость (м/с).
		double NyMax;		// Максимально допустимый для маневра Ny (ед).
		double NxMax;		// Максимально допустимый для маневра Nx (ед).
		double RTurn;		// Радиус разворота для наземных/морских целей (м).
	} path;
	struct { // параметры локатора
		char availability; // наличие локатора
		double minAz, maxAz; // размеры зоны по азимуту
		double minAm, maxAm; // размеры зоны по углу места
		double DcReview; // дальность обнаружения в обзоре
		double DcLockon[2]; // дальность захвата в ППС и ЗПС
		double DcDefeat[2]; // дальность пуска ракеты в ППС и ЗПС
	} locator;
	//
	TTargetDescription() {
		memset(name, 0, 128*sizeof(wchar_t));
		memset(short_name, 0, 64*sizeof(wchar_t));
		typeId        = 0;
		mode          = tgtModeUnknown;
		Class         = tgtClassUnknown;
		subClass      = tgtSubClassUnknown;
		size          = tgtSizeUnknown;
		engineType    = tgtEngineTypeUnkonwn;
		RCS           = 2;
		radarPortrait = 0;
		IrradiationType= tgtIrradTypeNo;
		velocityType  = tgtVelocityTypeMedium;
		mapSymbolId   = 0;
		path.K_gam    = 0.3;
		path.K_tet    = 0.01;
		path.K_psi    = 0.5;
		path.GamMax   = 70;
		path.VMax	= 270;		// Максимально допустимая приборная скорость (м/с).
		path.VMin	= 70;		// Минимально допустимая приборная скорость (м/с).
		path.NyMax	= 4;		// Максимально допустимый для маневра Ny (ед).
		path.NxMax	= 2;		// Максимально допустимый для маневра Nx (ед).
		path.RTurn	= 20;		// Радиус разворота для наземных/морских целей (м).
		memset(&locator, 0, sizeof(locator));
	}
};
//---------------------------------------------------------------------------
extern unsigned int dAirTargets_MinTypeId; // Минимальный тип воздушной цели
extern unsigned int dAirTargets_MaxTypeId; // Максимальный тип воздушной цели
extern unsigned int dSeaTargets_MinTypeId; // Минимальный тип морской цели
extern unsigned int dSeaTargets_MaxTypeId; // Максимальный тип морской цели
extern unsigned int dGndTargets_MinTypeId; // Минимальный тип наземной цели
extern unsigned int dGndTargets_MaxTypeId; // Максимальный тип наземной цели
//---------------------------------------------------------------------------
// библиотека типов целей
// пример использования:
//	const TTargetDescription &targetDescr = gTargetConfig[unType];
//---------------------------------------------------------------------------
extern std::map<unsigned int, TTargetDescription> gTargetConfig;
//---------------------------------------------------------------------------
// загрузить параметры целей
//---------------------------------------------------------------------------
bool openTargetConfig(const wchar_t *file_name);
//---------------------------------------------------------------------------
// поиск типа
//---------------------------------------------------------------------------
int findTargetDescription(const wchar_t *name);
//---------------------------------------------------------------------------
#endif
