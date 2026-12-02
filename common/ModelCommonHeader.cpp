/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelCommonHeader.cpp                                             |
| Copyright (c) Russian Avionics, 2017                                         |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| Common header file for all equipment models                                  |
|******************************************************************************/

#include <stdio.h>
#include "ModelCommonHeader.h"
#pragma hdrstop

//#pragma package(smart_init)
//---------------------------------------------------------------------------


// Кросс-массив имен моделей оборудования
TModelName ModelNames[MaxModelCount] = {
    "ImitARK_22"           ,  //  0
    "ModelCocpitAdapt"     ,  //  1
    "Spare1"               ,  //  2
    "ModelDInstrAdapt"     ,  //  3
    "ModelEkran"           ,  //  4
    "ModelFailure"         ,  //  5
    "Spare2"               ,  //  6
    "ModelILS"             ,  //  7
    "ModelKab"             ,  //  8
    "ImitVIM_95"           ,  //  9
    "ModelLocator"         ,  // 10
    "ModelMath"            ,  // 11
    "ModelNav"             ,  // 12
    "ModelNaved"           ,  // 13
    "ModelNoiseJet"        ,  // 14
    "ModelNSC"             ,  // 15
    "ModelPrjtionControl"  ,  // 16
    "ImitVND_94"           ,  // 17
    "ModelRMI"             ,  // 18
    "Spare3"               ,  // 19
    "ImitA_317_003"        ,  // 20
    "ModelSignTab"         ,  // 21
    "ModelSO"              ,  // 22
    "ModelSound"           ,  // 23
    "ModelSound2"          ,  // 24
    "ModelSound3"          ,  // 25
    "ModelSound4"          ,  // 26
    "ModelSPO"             ,  // 27
    "ModelSUV"             ,  // 28
    "ModelSUVVP"           ,  // 29
    "ModelSysOn"           ,  // 30
    "ModelTargets"         ,  // 31
    "ModelVisAdapt"        ,  // 32
    "ModelVoiceSys"        ,  // 33
    "ModelCocpitAdapt2"    ,  // 34
    "ModelDInstrAdapt2"    ,  // 35
    "ModelILS2"            ,  // 36
    "ModelKab2"            ,  // 37
    "ModelMath2"           ,  // 38
    "ModelSound5"          ,  // 39
    "ModelMFI1"            ,  // 40
    "ModelMFI2"               // 41
};
//---------------------------------------------------------------------------

char CommonMemoryName[32] = "RaNETFileMappingObject"; // Имя общей области памяти для всех моделей
char SRaNETRegKey    [64] = "\\Software\\Russian Avionics\\RaNET\\2.00"; // Ключ для записи настроек в реестр

TCommonModel *ModelMemory[MaxModelCount]; // Кросс-массив указателей на области памяти моделей
//---------------------------------------------------------------------------

int __fastcall ModelIndexByName(char *ModelName) //Находим номер модели по ее имени в массиве имен моделей
{
    for (int i=0; i<MaxModelCount; i++) if (!strcmp((char*)&ModelNames[i],ModelName)) return i;
    //Dialogs::MessageDlg(ModelName+": Could not map view of file.\n Unknown model name: """+ModelName+"""",mtError,TMsgDlgButtons()<<mbOK,0);
    return -1;
}
//---------------------------------------------------------------------------

//Подключение к общей памяти и получения указателей на начало (ReadBuf, только чтение)
//и на буфер чтения и записи внутри общего буфера взависимости от типа модели
bool MapCommonMemory(char *ModelName,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf)
{
    int ModelIndex;
    TCommonModel m, *p;

    ModelIndex=ModelIndexByName(ModelName); if (ModelIndex==-1) return false; // Ищем номер модели по ее имени
    *MapFile  = OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,CommonMemoryName); // Открываем общую область памяти
    if (*MapFile == NULL || *MapFile == INVALID_HANDLE_VALUE) return false;
    //Получаем указатель на начало буфера (только чтение)
    *ReadBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_READ,0,0,0); if (*ReadBuf == NULL) return false;
    //Получаем указатель на область вывода модели (чтение и запись)
    *WriteBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_WRITE,0,ModelIndex*sizeof(TCommonModel),sizeof(TCommonModel));
    if (*WriteBuf == NULL) return false;
    //Заполняем кросс-массив указателей на области данных моделей
    p=*ReadBuf; for (int i=0; i<MaxModelCount; i++) {ModelMemory[i]=p; p++;} return true;
}
//---------------------------------------------------------------------------

bool MapCommonMemory(int ModelIndex,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf)
{
    TCommonModel m, *p;

    if( ( ModelIndex < 0 ) || ( ModelIndex >= MaxModelCount ) ) return false;
    *MapFile  = OpenFileMappingA(FILE_MAP_ALL_ACCESS,FALSE,CommonMemoryName); //Открываем общую область памяти
    if (*MapFile == NULL || *MapFile == INVALID_HANDLE_VALUE) return false;
    //Получаем указатель на начало буфера (только чтение)
    *ReadBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_READ,0,0,0); if (*ReadBuf == NULL) return false;
    //Получаем указатель на область вывода модели (чтение и запись)
    *WriteBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_WRITE,0,ModelIndex*sizeof(TCommonModel),sizeof(TCommonModel));
    if (*WriteBuf == NULL) return false;
    //Заполняем кросс-массив указателей на области данных моделей
    p=*ReadBuf; for (int i=0; i<MaxModelCount; i++) {ModelMemory[i]=p; p++;} return true;
}
//---------------------------------------------------------------------------

bool MapCommonMemory(int Index,const char *MapName,HANDLE *MapFile,TCommonModel **ReadBuf,TCommonModel **WriteBuf)
{
    //Открываем общую область памяти
    *MapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, MapName);
    if (*MapFile == NULL || *MapFile == INVALID_HANDLE_VALUE) return false;
    // Получаем указатель на начало буфера (только чтение)
    *ReadBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_READ,0,0,0); if (*ReadBuf == NULL) return false;
    //Получаем указатель на область вывода модели (чтение и запись)
    *WriteBuf = (TCommonModel*)MapViewOfFile(*MapFile,FILE_MAP_WRITE,0,Index*sizeof(TCommonModel),sizeof(TCommonModel));
    if (*WriteBuf == NULL) return false; return true;
}
//---------------------------------------------------------------------------

bool MapCommonMemory(const char *MapName,HANDLE *MapFile,TCommonModel **Buf, DWORD Access)
{
    //Открываем общую область памяти
    *MapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, MapName);
    if (*MapFile == NULL || *MapFile == INVALID_HANDLE_VALUE) return false;
    // Получаем указатель на начало буфера
    *Buf = (TCommonModel*)MapViewOfFile(*MapFile,Access,0,0,0);
    if (*Buf == NULL) return false; return true;
}
//---------------------------------------------------------------------------

//Отключение от общей памяти
bool UnMapCommonMemory(HANDLE MapFile,TCommonModel *ReadBuf,TCommonModel *WriteBuf)
{
    if (ReadBuf!=NULL) UnmapViewOfFile(ReadBuf);
    if (WriteBuf!=NULL) UnmapViewOfFile(WriteBuf);
    if (MapFile!=0 && MapFile!=INVALID_HANDLE_VALUE) CloseHandle(MapFile);
    return true;
}
//---------------------------------------------------------------------------

// заполнить кросс-массив указателей - для legacy-моделей ОБЯЗАТЕЛЬНО вызвать после MapCommonMemory
void FillLegacyCrossMemory(TCommonModel **ReadBuf,TCommonModel *ModuleMemory[],int MaxModuleCount)
{
    TCommonModel *p=*ReadBuf;
    for(int i=0; i<MaxModuleCount; i++) {ModuleMemory[i]=p; p++;}
}
//---------------------------------------------------------------------------

#ifndef com_funcsH
//Создаем почтовое окно для обмена почтой между моделями
HWND CreateMailWindow(char *ModelName, HINSTANCE hInstance, WNDPROC WndProc)
{
    HWND hMailWindow = NULL;

    if(hInstance != NULL) {
    #ifdef UNICODE
        wchar_t ClassName[129];
        wchar_t wcModelName[129];
        memset(ClassName, 0, sizeof(ClassName));
        memset(wcModelName, 0, sizeof(wcModelName));
        mbstowcs(wcModelName, ModelName, strlen(ModelName));
        //Формируем имя класса окна, оно же будет и именем окна (например, ModelXXXMailWindow)
        //По этим именам сервис будет искать в системе почтовое окно модели и передавать в него почту
        swprintf(ClassName, L"%sMailWindow", wcModelName);
    #else
        char ClassName[129];
        memset(ClassName, 0, sizeof(ClassName));
        //Формируем имя класса окна, оно же будет и именем окна (например, ModelXXXMailWindow)
        //По этим именам сервис будет искать в системе почтовое окно модели и передавать в него почту
        sprintf(ClassName, "%sMailWindow", ModelName);
    #endif
        //Формируем буфер параметров для CreateWindow
        WNDCLASS WndClass;
        memset(&WndClass, 0, sizeof(WndClass));
        WndClass.lpfnWndProc   = WndProc;
        WndClass.hInstance     = hInstance;
        WndClass.lpszMenuName  = NULL;
        WndClass.lpszClassName = ClassName;
        //Регистрируем класс окна в системе
        RegisterClass(&WndClass);
        //Создаем почтовое окно модели
        hMailWindow = CreateWindow(ClassName,ClassName,0,0,0,10,10,HWND_MESSAGE,NULL,hInstance,NULL);
    }

    return hMailWindow;
}
// ---------------------------------------------------------------------------

//Разовая пересылка буфера данных с гарантией доставки от модели с именем FromModel для модели с именем ToModel
LRESULT SendModelMail(const char *pCommonMemoryName, char *FromModel, char *ToModel, void *ABuf, int ABufSize)
{
    HWND h = NULL;
    tagCOPYDATASTRUCT d;
    char *Buf = NULL;
    char s[129];
    int PrefixSize = 0;
    LRESULT result = 0;

#ifdef UNICODE
    wchar_t ws[129], wcmn[129];
    memset(ws, 0, sizeof(ws));
    memset(wcmn, 0, sizeof(wcmn));
    mbstowcs(wcmn, pCommonMemoryName, strlen(pCommonMemoryName));
    //Имя окна RaNET
    swprintf(ws, L"RaNET [%s]", wcmn);
    //Ищем ссылку на главное окно сервиса
    h = FindWindowExW(/*HWND_MESSAGE*/NULL, NULL, L"TfmRaNET", ws);
    if(h == NULL)
        h = FindWindowExW(/*HWND_MESSAGE*/NULL, NULL, L"TfmRaNET", L"RaNET");
#else
    memset(s, 0, sizeof(s));
    //Имя окна RaNET
    sprintf(s, "RaNET [%s]", pCommonMemoryName);
    //Ищем ссылку на главное окно сервиса
    h = FindWindowExA(/*HWND_MESSAGE*/NULL, NULL, "TfmRaNET", s);
    if(h == NULL)
        h = FindWindowExA(/*HWND_MESSAGE*/NULL, NULL, "TfmRaNET", "RaNET");
#endif
    if(h != NULL) {
        memset(s, 0, sizeof(s));
        //Собираем транспортный буфер
        if((FromModel != NULL) && (ToModel != NULL))
            //Записываем в транспортный буфер префикс пакета
            sprintf(s, "%s;%s;", FromModel, ToModel);
        PrefixSize = strlen(s);
        if((PrefixSize > 0) && (ABufSize > 0))
            //Добавляем место для почтового пакета модели
            Buf = new char[PrefixSize + ABufSize];
        if(Buf != NULL) {
            if(PrefixSize > 0)
                //Копируем пакет модели в транспортный буфер
                memcpy(Buf, s, PrefixSize);
            if( (ABuf != NULL) && (ABufSize > 0) )
                //Копируем пакет модели в транспортный буфер
                memcpy(&Buf[PrefixSize], ABuf, ABufSize);
            //Заполняем параметры для COPYDATA
            d.dwData = 0;
            d.cbData = PrefixSize + ABufSize;
            d.lpData = Buf;
            //Отправляем почту сервису
            result = SendMessage(h, WM_COPYDATA, 0, (LPARAM)((LPVOID)&d));
            delete[] Buf;
        }
    }
    else
        result = 0;

    return result;
}
// ---------------------------------------------------------------------------

//Разовая пересылка буфера данных с гарантией доставки от модели с именем FromModel для модели с именем ToModel
LRESULT SendModelMail(char *FromModel, char *ToModel, void *ABuf, int ABufSize)
{
    return SendModelMail(CommonMemoryName, FromModel, ToModel, ABuf, ABufSize);
}
// ---------------------------------------------------------------------------

// Функция обработки сообщения Windows-приложения для нормальной работы почты,
// если в приложении не вызван "Application->Run" и нет собственной обработки оконных сообщений
BOOL WINAPI ProcessMessages(HWND hMsgWnd)
{
    MSG Msg;
    while(PeekMessage(&Msg, hMsgWnd, 0, 0, PM_REMOVE)) {
        TranslateMessage(&Msg);
        DispatchMessage(&Msg);
    }
    return TRUE;
}
// ---------------------------------------------------------------------------
#endif  // #ifndef com_funcsH
// ---------------------------------------------------------------------------

