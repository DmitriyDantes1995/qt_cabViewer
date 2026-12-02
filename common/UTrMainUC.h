//---------------------------------------------------------------------------
// Модуль с функциями для перевода
// Методика работы в общем случае:
//1. Перевести все объекты со строками, включая форму в юникодовские (библиотека Tnt)
//2. Создать объект типа  TTranslator, на вход имя файла словаря, если его имя отличается от имени по умолчанию,
//    или он лежит не в каталоге с исполняемым файлом модели(программы)
//3. Вставить вызов функции  SetLanguage с параметром кодом языка
//4. В обработку события OnCreate формы вставить вызов функции TranslateForm, с параметром указателем на форму
//5. Для перевода строк на русском языке вызывать функцию TranslateStringConst, с параметром - русской строкой,
//   если в строке есть  сиволы \r\n или =, добавить второй параметр со значением true. Возвращает строку на языке
//   указанном в SetLanguage
//   Добавить в объявления параметр _M_CEE
//6. Для перевода строк с любого языка вызывать функцию TranslateString,  аналогично TranslateStringConst,
//   но передается указатель на строку и добавляется параметр с языком с которого переводить,
//   функция возвращает язык на который строка переведена
//7. Для перевода списка строк вызывать функцию TranslateStringList, аналогично   TranslateString,
//    но передается указатель на список строк и нет параметра для обработки \r\n или =
//8. Для формирования меню со списком используемых языков для выбора служит функция GetLanguages
//   которая возвращает список названий языков для меню, их кодов для использования в SetLanguage и т.п.,
//   при задании numLng = 0 функция возвращает количество языков
//9. Для получения кода языка по названию в меню служит функция GetCodePage
//10. чтобы параллельно с переводом сохранить переводимые строки в файл вызовите
//    SaveRusStringsToFile(true); по завершению работы в этом случае необходимо удалить объект  типа TTranslator
//11.  Для перевода заголовков колонок компонента VirtualStringTree, Добавить в объявления параметр
//     VTREE

#ifndef UTrMainUCH
#define UTrMainUCH
//---------------------------------------------------------------------------
#define  TTRANSLATOR_VER  (WideString)(L"Версия модуля перевода '7'. ")    //версия модуля

//#include <Classes.hpp>
//#include <Forms.hpp>
//#include <WideStrings.hpp>
//#include "language.h"
#ifdef VTREE
  #include "VirtualTrees.hpp"
 //  #include "aTrees.hpp"
#endif


//#define SETTINGS_FILE             L"LngSettings.ini"
#define DICT_FILE                 L"Dictionaries.ini"
#define DICT_DIR                  L"Lang\\"
#define LNG_CONST                 L"Dict"
#define CODE_CONST                L"CodePage"
#define LNG_IDENT                 (WideString)L"Lng"
#define NUM_SLUJ_SECT             2
#define MAIN_LANGUAGE             0x419
#define SETTINGS                  L"SETTINGS"
#define ADEPT_CONST               L"AdeptToUnicode"
#define MAX_LNG                   32
#define RAZD                      L"/"

//#include <locale>
#include "IniFiles.hpp"
//int fnGetComponentsInfo( TTntForm *pForm, TTntStringList *pStrList, bool blStringsSorting );
//int fnPutComponentsInfo( TTntForm *pForm, TTntStringList *pStrList );
struct TTranslateErrors
{
  unsigned int DifferDictCount        :  1;//разное количество словарей в разделе DICT и их реализаций
  unsigned int NoDict                 :  1;//нет словарей
  unsigned int NoSection              :  1;//нет одной из служебной секции
  unsigned int DifferWordsCount       :  1;//разное количество слов в словарях
  unsigned int WordsDup               :  1;//одинаковые фразы в словарях
  unsigned int Reserve                : 27;//резерв
};
//using namespace std;
////---------------------------------------------------------------------------
//using std::codecvt;
//#ifndef _NULLCODECVT
//#define _NULLCODECVT
//typedef codecvt <wchar_t, char, mbstate_t> NullCodecvtBase;
//
//class NullCodecvt: public NullCodecvtBase
//{
//public:
//  typedef wchar_t _E;
//  typedef char _To;
//  typedef mbstate_t _St;
//  explicit NullCodecvt(std::size_t _R=0): NullCodecvtBase(_R) {}
//
//protected:
//  virtual result do_in(_St& _State, const _To* _F1, const _To* _L1, const _To*& _Mid1, _E* F2, _E* _L2, _E*& _Mid2) const { return noconv; }
//  virtual result do_out(_St& _State, const _E* _F1, const _E* _L1, const _E*& _Mid1, _To* F2, _To* _L2, _To*& _Mid2) const { return noconv; }
//  virtual result do_unshift(_St& _State, _To* _F2, _To* _L2, _To*& _Mid2 ) const { return noconv; }
//  virtual int do_length(const _St& _State, const _To* _F1, const _To* _L1, std::size_t _N2) const _THROW0()
//    { return (_N2 < (std::size_t)(_L1 - _F1)) ? _N2 : _L1 - _F1 ; }
//  virtual bool do_always_noconv() const _THROW0() { return true; }
//  virtual int do_max_length() const _THROW0() { return 2; }
//  virtual int do_encoding() const _THROW0() { return 2; }
//};
//
/*
#define IMBUE_NULL_CODECVT(outputFile) \
{ \
  NullCodecvt* pNullCodecvt = new NullCodecvt ; \
  locale loc = locale::classic() ; \
  loc._Addfac(pNullCodecvt , NullCodecvt::id, NullCodecvt::_Getcat()) ; \
  (outputFile).imbue(loc) ; \
}
#endif
*/

class TDictItem : public TStringList
{
  public:
    int    LangID;            //Идентификатор языкаb 0x419, 0x409
    String MenuCaption, //Название языка в меню "Русский", "English"
    DictName;   //название словаря   "Russian", "English (United States)"
};
//struct TPPLStrList: public TStringList
//{
//  TPPLStrList(char Del): TStringList()
//    { StrictDelimiter = true; Delimiter = Del; }
//};

//class TWideStringList1 : public TWideStringList
//{   public:
//      TWideStringList1(){};
//
//};

//enum enLang { lRus, lEng, lFra };
typedef String (*TaTrNotifyEvent)(IN String Dict,IN String KeyWord,IN String translatedWord,IN String newWord);

class TTranslator
{
  int numDict;       //количество разделов после служебных (количество словарей)
  int CurrentLng;     // язык установленный через SetLanguage для запоминагния, на какой язык были переведены формы;
  int  LanguageCnt;   //количество языков
  TTranslateErrors  uErrors; //ошибки
  bool AdeptToUn;
  bool NoTranslateGl; // не переводим из-за ошибок в файле словаря
  bool  SaveWRD;      // признак добавления строк в словарь (по умолчанию отключен) выставляется через SaveRusStringsToFile
  TStringList *SL_saveWRD; //список строк для добавления в словарь
  TIniFile *DictFile; // объект словаря (ini)
  TStringList *pslSections;//список разделов
  TStringList *dictList;// список словарей
  TStringList *CodeList;// список c таблицей кодов языков
  TDictItem *pKeyList;   // указатель на сортированный список текущего языка
  TDictItem *pValueList;  // указатель на не сортированный список языка на который переводить (соотв сортировке pKeyList)
  TDictItem* DictItems[MAX_LNG]; //одномерные списки языков, сортированный русский, остальные не сорт. соотв. сортировке русского
  TaTrNotifyEvent FOnSelTrStr; //  событие для выбора на какую строку перевести
 //  TWideStringList *TWSL[200];
//  bool AddWords;
  String  RusString; //строка с р4усскими символами
 //  void SaveIni(WideString newWord);
  void AddIni(String newWord);  //добавляет строку во все словари
  void ShowList(String ACaption, TStringList* sl); // показывает список
  void SaveListToFile(String FileName, TStringList* sl);  //сохраняет список строк в файл
  String ShowSaveWRD(String Ext);  //создает диалог для сохранения файла,
  // на вход расширение по умолчанию, на выходе имя файла
  void SetTranslateLists(int curLng); //создает списки строк для перевода с curLng на новый
  void __fastcall saveForm(TForm *pForm); // добавляет данные из формы pForm (широкие строки) в SL_saveWRD
  int GetComponentsInfo( TForm *pForm, TDictItem *pStrList ); //добавляет  данные из формы pForm
  //(широкие строки) в список pStrList
  int PutComponentsInfo( TForm *pForm, TDictItem *pKeyStrList,TDictItem *pValStrList );//перевести форму pForm (широкие строки), pKeyStrList на языке формы pValStrList на который надо перевести
  String GetDFMStr(AnsiString AS); //перевести строку (AS) в формате исходника формы в русскую строку
  void GetCPPStr(AnsiString AS,TStringList* WS,TStringList* WCommentSL, int Index,String ShortFileName);
  //перевести строку (AS) в формате сишного исходника и добавить ее в WS, в WCommentSL добавть + номер
  //строки Index и название исходного файла  ShortFileName
  String AdeptRusWord(String newWord); //на выходе русская фраза для добавления в словарь,
  // отфильтровывает или заменяет не разрешенные символы
  String AdeptWord(String newWord);  //проверяет и исправляет строку
  String DeleteRN(String newWord); //заменяет обратно \\r\\n (/равно/) на \r\n(=)
//  void ppl_CollectStr(String Str, TStringList* slDictionary);
//  void ppl_CollectFile(String File, TStringList* slDictionary);
  int TranslateWord( TDictItem *pKeyStrList,TDictItem *pValStrList,String *TrWord );
  void __fastcall TranslateControl( TControl *pCtrl, TDictItem *pKeyStrList,TDictItem *pValStrList );
  void VirtualSTreeTr(TDictItem *pKeyStrList,TDictItem *pValStrList, System::TObject* pCurObject);
  void __fastcall TranslateStrings(TDictItem *pKeyStrList,TDictItem *pValStrList, System::TObject* pCurObject);
//  String ppl_ShortGroupTitle(String Str);
  String FileNameWRD;//имя файла для сохранения строк

public:
  int newLng; //язык на который переводить
  bool RNAlwaysOn; //включить замену запрещенных символов (увеличивает время перевода)
  TTranslator(AnsiString Filename=ExtractFilePath(Application->ExeName)+AnsiString(DICT_FILE));//lng - язык на который перводить по умолчанию
  ~TTranslator();
  void SetLanguage(int codeLng);  //переводит формы на язык codeLng и codeLng становится языком для перевода(newLng=codeLng)
  void TranslateForm(TForm *pForm,int* curLng=NULL);  //save - для добавления новых слов на русском в словари
  String TranslateStringConst(String ws,bool RN=false);//перевести русскую строку ws. RN==true, если в строке есть символы \r\n или =
  void SaveRusStringsToFile(bool Save,String FileName=L"");//если Save==true, данные с помощью функций перевода будут сохраняться в файл
  //если не указывать  второй параметр, при вызове деструктора откроется окно для выбора имени файла, куда сохранять. Сохранение в файл
  // происходит в деструкторе (необходимо вызвать)
  void SaveStringsFromFile(String FromFileName,  TStringList* WSL,TStringList* WCommentSL); //сохраняет
  //русские строки из ресурсного файла в WSL, коммнетарий где находится строка в WCommentSL
  void SaveMainList( String filename); //сохраняет русские строки из текущего
  void TranslateFile(String TrFileName); //добавляет перевод в файл словаря TrFileName из файла словаря указанном в конструкторе
  int GetLanguages(String *languages,int *CodePages, int numLng);  //возврашает список назвагний словарей в меню и их коды,
  // numLng-размер массива, возвращает количествао языков в словаре
  int GetCodePage(String language);//на вход название языка в меню из раздела LNG_CONST, на выходе код языка
  int TranslateString(String *ws, int curLng,bool RN=false);  //аналогично TranslateStringConst,
  // но передается указатель на строку и добавляется параметр с языком с которого переводить,
  //   функция возвращает язык на который строка переведена
  void TranslateStringList(TStringList* ws,int* curLng);// аналогично   TranslateString,
  //    но передается указатель на список строк и нет параметра для обработки \r\n и =
  void AdeptToUnicode();
  int AddStringListToDict(TStringList* ws); //добавляет строку во все словари и записывает словарь
  __property  bool  NoTranslate = { read = NoTranslateGl }; //для считывания ошибок
  __property  int    LanguageCount ={read = LanguageCnt};
  __property  TTranslateErrors  Errors= {read= uErrors};
  __property TaTrNotifyEvent OnSelTrString = {read=FOnSelTrStr,write=FOnSelTrStr};  // событие для вызова функции с целью выбора на
  //какую строку перевести, если есть разные варианты перевода, вызывается из TranslateFile.
  __property int LngCodeOfApplication = {read=CurrentLng};// язык приложения установленный через SetLanguage

};

#endif
