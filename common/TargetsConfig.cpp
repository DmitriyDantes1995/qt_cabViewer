//---------------------------------------------------------------------------

#pragma hdrstop

#include "TargetsConfig.h"
#include <System.Classes.hpp>
#include <System.JSON.hpp>
//---------------------------------------------------------------------------
#pragma package(smart_init)

//---------------------------------------------------------------------------
unsigned int dAirTargets_MinTypeId; // ћинимальный тип воздушной цели
unsigned int dAirTargets_MaxTypeId; // ћаксимальный тип воздушной цели
unsigned int dSeaTargets_MinTypeId; // ћинимальный тип морской цели
unsigned int dSeaTargets_MaxTypeId; // ћаксимальный тип морской цели
unsigned int dGndTargets_MinTypeId; // ћинимальный тип наземной цели
unsigned int dGndTargets_MaxTypeId; // ћаксимальный тип наземной цели
//---------------------------------------------------------------------------
std::map<unsigned int, TTargetDescription> gTargetConfig;
//---------------------------------------------------------------------------
bool openTargetConfig(const wchar_t *file_name)
{
	TJSONObject *root = NULL;
	TJSONPair *pair;
	TJSONValue *value;
	// проверка наличи€ файла
	if(!Sysutils::FileExists(file_name)) return false;
	// читаем файл
	TStringList *file_data = new TStringList;
	file_data->LoadFromFile(file_name/*, TEncoding::UTF8*/);
	// если файл содержит данные, парсим их
	if(file_data->Count) root = (TJSONObject*)TJSONObject::ParseJSONValue(file_data->Text);
	delete file_data;
	// парсинг не удалс€
	if(!root) return false;
	// парсинг прошел успешно, разбираем пары
	gTargetConfig.clear();
	// диапазоны id дл€ разных типов целей
	if((pair = root->Get(L"dAirTargets")) && (value = pair->JsonValue))
	{
		if(pair = ((TJSONObject*)value)->Get(L"MinTypeId")) dAirTargets_MinTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
		if(pair = ((TJSONObject*)value)->Get(L"MaxTypeId")) dAirTargets_MaxTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
	}
	if((pair = root->Get(L"dSeaTargets")) && (value = pair->JsonValue))
	{
		if(pair = ((TJSONObject*)value)->Get(L"MinTypeId")) dSeaTargets_MinTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
		if(pair = ((TJSONObject*)value)->Get(L"MaxTypeId")) dSeaTargets_MaxTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
	}
	if((pair = root->Get(L"dGndTargets")) && (value = pair->JsonValue))
	{
		if(pair = ((TJSONObject*)value)->Get(L"MinTypeId")) dGndTargets_MinTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
		if(pair = ((TJSONObject*)value)->Get(L"MaxTypeId")) dGndTargets_MaxTypeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
	}
	// описание типов
	if((pair = root->Get(L"targetType")) && (value = pair->JsonValue))
	{
		TJSONArray *types = (TJSONArray*)value;
		for(int i=0; i<types->Size(); i++)
		{
			TTargetDescription type;
			TJSONObject *obj = (TJSONObject*)types->Get(i);
			if(pair = obj->Get(L"name")) wcscpy(type.name, ((TJSONString*)pair->JsonValue)->Value().w_str());
			if(pair = obj->Get(L"short name")) wcscpy(type.short_name, ((TJSONString*)pair->JsonValue)->Value().w_str());
			if(pair = obj->Get(L"shortname"))  wcscpy(type.short_name, ((TJSONString*)pair->JsonValue)->Value().w_str());
			if(pair = obj->Get(L"typeId")) type.typeId = ((TJSONNumber*)pair->JsonValue)->AsInt;
			if(pair = obj->Get(L"mode"))
			{
				UnicodeString mode = ((TJSONString*)pair->JsonValue)->Value();
				if     (mode == L"air"   ) type.mode = tgtModeAir;
				else if(mode == L"marine") type.mode = tgtModeMarine;
				else if(mode == L"ground") type.mode = tgtModeGround;
			}
			if(pair = obj->Get(L"class"))
			{
				UnicodeString Class = ((TJSONString*)pair->JsonValue)->Value();
				if     (Class == L"aircraft"  ) type.Class = tgtClassAircraft;
				else if(Class == L"helicopter") type.Class = tgtClassHelicopter;
				else if(Class == L"ship"      ) type.Class = tgtClassShip;
				else if(Class == L"mobile"    ) type.Class = tgtClassMobile;
				else if(Class == L"static"    ) type.Class = tgtClassStatic;
				else if(Class == L"missile"   ) type.Class = tgtClassMissile;
			}
			if(pair = obj->Get(L"subclass"))
			{
				UnicodeString subClass = ((TJSONString*)pair->JsonValue)->Value();
				if     (subClass == L"transport"        ) type.subClass = tgtSubClassTransport;
				else if(subClass == L"attack"           ) type.subClass = tgtSubClassAttack;
				else if(subClass == L"interceptor"      ) type.subClass = tgtSubClassInterceptor;
				else if(subClass == L"fighter"          ) type.subClass = tgtSubClassFighter;
				else if(subClass == L"training"         ) type.subClass = tgtSubClassTraining;
				else if(subClass == L"refuelling tanker") type.subClass = tgtSubClassRefuellingTanker;
				else if(subClass == L"refuellingtanker" ) type.subClass = tgtSubClassRefuellingTanker;
				else if(subClass == L"fighter/bomber"   ) type.subClass = tgtSubClassFighterBomber;
				else if(subClass == L"strategic bomber" ) type.subClass = tgtSubClassStrategicBomber;
				else if(subClass == L"strategicbomber"  ) type.subClass = tgtSubClassStrategicBomber;
				else if(subClass == L"utility"          ) type.subClass = tgtSubClassUtility;
				else if(subClass == L"civil utility"    ) type.subClass = tgtSubClassCivilUtility;
				else if(subClass == L"wide-body jet"    ) type.subClass = tgtSubClassWideBodyJet;
				else if(subClass == L"wide-bodyjet"     ) type.subClass = tgtSubClassWideBodyJet;
				else if(subClass == L"narrow-body jet"  ) type.subClass = tgtSubClassNarrowBodyJet;
				else if(subClass == L"narrow-bodyjet"   ) type.subClass = tgtSubClassNarrowBodyJet;
				else if(subClass == L"business jet"     ) type.subClass = tgtSubClassBusinessJet;
				else if(subClass == L"businessjet"      ) type.subClass = tgtSubClassBusinessJet;
				else if(subClass == L"uav"              ) type.subClass = tgtSubClassUAV;
				else if(subClass == L"awacs"            ) type.subClass = tgtSubClassAWACS;
				else if(subClass == L"destroyer"        ) type.subClass = tgtSubClassDestroyer;
				else if(subClass == L"tanker"           ) type.subClass = tgtSubClassTanker;
				else if(subClass == L"aircraft carrier" ) type.subClass = tgtSubClassAircraftCarrier;
				else if(subClass == L"aircraftcarrier"  ) type.subClass = tgtSubClassAircraftCarrier;
				else if(subClass == L"cruiser"          ) type.subClass = tgtSubClassCruiser;
				else if(subClass == L"corvette"         ) type.subClass = tgtSubClassCorvette;
				else if(subClass == L"ifv"              ) type.subClass = tgtSubClassIFV;
				else if(subClass == L"sam"              ) type.subClass = tgtSubClassSAM;
				else if(subClass == L"tank"             ) type.subClass = tgtSubClassTank;
				else if(subClass == L"cruise missile"   ) type.subClass = tgtSubClassCruiseMissile;
				else if(subClass == L"cruisemissile"    ) type.subClass = tgtSubClassCruiseMissile;
				else if(subClass == L"AA missile"       ) type.subClass = tgtSubClassAAMissile;
				else if(subClass == L"AS missile"       ) type.subClass = tgtSubClassASMissile;
				else if(subClass == L"SA missile"       ) type.subClass = tgtSubClassSAMissile;
			}
			if(pair = obj->Get(L"size"))
			{
				UnicodeString size = ((TJSONString*)pair->JsonValue)->Value();
				if     (size == L"small" ) type.size = tgtSizeSmall;
				else if(size == L"medium") type.size = tgtSizeMedium;
				else if(size == L"big"   ) type.size = tgtSizeBig;
			}
			if(pair = obj->Get(L"engineType"))
			{
				UnicodeString engineType = ((TJSONString*)pair->JsonValue)->Value();
				if     (engineType == L"turbofan"  ) type.engineType = tgtEngineTypeTurbofan;
				else if(engineType == L"turboshaft") type.engineType = tgtEngineTypeTurboshaft;
				else if(engineType == L"turbojet"  ) type.engineType = tgtEngineTypeTurbojet;
				else if(engineType == L"prop"      ) type.engineType = tgtEngineTypeProp;
				else if(engineType == L"turboprop" ) type.engineType = tgtEngineTypeTurboprop;
			}
			if(pair = obj->Get(L"RCS")) type.RCS = ((TJSONNumber*)pair->JsonValue)->AsDouble;
			if(pair = obj->Get(L"radarPortrait")) type.radarPortrait = ((TJSONNumber*)pair->JsonValue)->AsInt;
			if(pair = obj->Get(L"IrradiationType"))
			{
				UnicodeString irradType = ((TJSONString*)pair->JsonValue)->Value().UpperCase();
				if     (irradType == L"P") type.IrradiationType = tgtIrradTypeP;
				else if(irradType == L"Z") type.IrradiationType = tgtIrradTypeZ;
				else if(irradType == L"X") type.IrradiationType = tgtIrradTypeX;
				else if(irradType == L"H") type.IrradiationType = tgtIrradTypeH;
				else if(irradType == L"F") type.IrradiationType = tgtIrradTypeF;
				else if(irradType == L"C") type.IrradiationType = tgtIrradTypeC;
			}
			if(pair = obj->Get(L"velocityType"))
			{
				UnicodeString velocityType = ((TJSONString*)pair->JsonValue)->Value();
				if     (velocityType == L"low"   ) type.velocityType = tgtVelocityTypeLow;
				else if(velocityType == L"medium") type.velocityType = tgtVelocityTypeMedium;
				else if(velocityType == L"high"  ) type.velocityType = tgtVelocityTypeHight;
			}
			if(pair = obj->Get(L"mapSymbolId")) type.mapSymbolId = ((TJSONNumber*)pair->JsonValue)->AsInt;
			// параметры модели
			if((pair = obj->Get(L"model")) && (value = pair->JsonValue))
			{
				if(pair = ((TJSONObject*)value)->Get(L"K_gam"))  type.path.K_gam  = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"K_tet"))  type.path.K_tet  = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"K_psi"))  type.path.K_psi  = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"GamMax")) type.path.GamMax = ((TJSONNumber*)pair->JsonValue)->AsDouble;
			}
			// параметры локатора
			if((pair = obj->Get(L"locator")) && (value = pair->JsonValue))
			{
				type.locator.availability = true;
				if(pair = ((TJSONObject*)value)->Get(L"minAz")) type.locator.minAz = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"maxAz")) type.locator.maxAz = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"minAm")) type.locator.minAm = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"maxAm")) type.locator.maxAm = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"DcReview")) type.locator.DcReview = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"DcLockon_0")) type.locator.DcLockon[0] = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"DcLockon_1")) type.locator.DcLockon[1] = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"DcDefeat_0")) type.locator.DcDefeat[0] = ((TJSONNumber*)pair->JsonValue)->AsDouble;
				if(pair = ((TJSONObject*)value)->Get(L"DcDefeat_1")) type.locator.DcDefeat[1] = ((TJSONNumber*)pair->JsonValue)->AsDouble;
			}
			// добавл€ем в список типов, если задан id
			if(type.typeId) gTargetConfig[type.typeId] = type;
		}
	}
	return true;
}
//---------------------------------------------------------------------------
bool autoLoad = openTargetConfig(L"TargetsConfig.jdata");
//---------------------------------------------------------------------------
int findTargetDescription(const wchar_t *name)
{
	if(!name) return 0;
	for(std::map<unsigned int, TTargetDescription>::const_iterator i=gTargetConfig.begin(); i!=gTargetConfig.end(); i++)
		if(!wcscmp(name, i->second.name) || !wcscmp(name, i->second.short_name)) return i->first;
	return 0;
}
//---------------------------------------------------------------------------

