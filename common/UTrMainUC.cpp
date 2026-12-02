//---------------------------------------------------------------------------

#include <vcl.h>
#include "UTrMainUC.h"
#include <fstream.h>
#include <CheckLst.hpp>
//#include <ComCtrls.hpp>
//#include <Controls.hpp>
//#include <ExtCtrls.hpp>
#include <Grids.hpp>
//#include <StdCtrls.hpp>
//#include "typinfo.hpp"
//#include "translator.h"
//#define SHOW_ER_LIST

#pragma hdrstop
//---------------------------------------------------------------------------

#pragma package(smart_init)
//---------------------------------------------------------------------------

#ifdef VTREE
  #pragma link "VirtualTrees"
#endif
//---------------------------------------------------------------------------


int __fastcall SortByLeftParts(TStringList* List, int Index1, int Index2)
{ int pos,len;

  String S1,S2;
  S1=List->Strings[Index1];
  pos=S1.Pos(L"=");
  if(pos!=0)
  {
    len=S1.Length();
    S1.Delete(pos,len-pos+1);
  }
  S2=List->Strings[Index2];
  pos=S2.Pos(L"=");
  if(pos!=0)
  {
    len=S2.Length();
    S2.Delete(pos,len-pos+1);
  }
  return(CompareStr(S1,S2));
}
//enLang    TTranslator::FLang     = lRus;
//WideString  *TTranslator::FLangText = TEXT_RUS;
//------------------------------------------------------------------------------------------
TTranslator::TTranslator(AnsiString Filename)
{  bool first[10];
  SYSTEMTIME curTime;
  int firstOffset=0;
  int i,j,k,len,pos,wordCount=-1;
  String SourceLngDict,WSt;
  TStringList * ErrSL=NULL, *SL0=NULL;
  SL_saveWRD = new TStringList; //список русских слов для сохранения
  SL_saveWRD->Sorted=true; SL_saveWRD->CaseSensitive=true; SL_saveWRD->Duplicates=System::Types::dupIgnore;
  SL_saveWRD->Clear();
  FileNameWRD=L"";//имя файла для перевода
  CurrentLng=MAIN_LANGUAGE;
  NoTranslateGl=false;
  RusString = L"ЙйЦцУуКкЕеЁёНнГгШшЩщЗзХхЪъФфЫыВвАаПпРрОоЛлДдЖжЭэЯяЧчСсМмИиТтЬьБбЮю";
  memset(&uErrors,0,sizeof(uErrors));
  RNAlwaysOn=false;
  pKeyList=NULL;
  pValueList=NULL;
  SaveWRD=false;
  newLng=MAIN_LANGUAGE;
  String firstString;
  if( Filename.IsEmpty() )
  {
    Filename=ExtractFilePath(Application->ExeName)+AnsiString(DICT_FILE);
  }
  if( ( ExtractFilePath( Filename ).IsEmpty() ) || ( !FileExists( Filename ) ) )
  {
    Filename=ExtractFilePath(Application->ExeName)+DICT_DIR+Filename;
  }
  DictFile = new TIniFile(Filename);
  GetSystemTime(&curTime);
  firstString = TTRANSLATOR_VER+String("Cловарь '")+ String(Filename) + String("'. Приложение '") +(String)ExtractFileName(Application->ExeName) +L"' создан в " + (String)IntToStr(curTime.wHour)+L":"+
  (String)IntToStr(curTime.wMinute) + L" "+(String)IntToStr(curTime.wDay)+ L"."+(String)IntToStr(curTime.wMonth)+
  + L"."+(String)IntToStr(curTime.wYear);
   //  DictFile->CaseSensitive=true;
  pslSections = new TStringList;
  pslSections->Sorted=false; pslSections->CaseSensitive=false; pslSections->Duplicates=System::Types::dupIgnore;
  dictList = new TStringList;
  dictList->Sorted=false; dictList->CaseSensitive=false; dictList->Duplicates=System::Types::dupAccept;
  dictList->Clear();
  CodeList = new TStringList;
  CodeList->Sorted=false; CodeList->CaseSensitive=false; CodeList->Duplicates=System::Types::dupIgnore;
  CodeList->Clear();
  AdeptToUn = true; //DictFile->ReadBool(SETTINGS,ADEPT_CONST,false);

  //  DictFile->CaseSensitive=false;
  // формирование списка словарей
  DictFile->ReadSectionValues( LNG_CONST, dictList);

  // считывание таблицы кодов языков
  DictFile->ReadSectionValues( CODE_CONST, CodeList);

  //считываем в список строк названия всех разделов
  DictFile->ReadSections(pslSections);
  LanguageCnt=dictList->Count;
  if(LanguageCnt<2)  NoTranslateGl  = true;
  numDict = pslSections->Count - NUM_SLUJ_SECT;  //количество разделов после служебных (количество словарей)
  if(LanguageCnt!=numDict+1)
  {
      uErrors.DifferDictCount=1;
      //NoTranslateGl  = true; //не переводить при не совпадении количества словарей и количества языков для перевода
  }
  //2а раздела служебных:
  if(numDict<=0){  NoTranslateGl  = true; uErrors.NoDict=1; }//если нет словарей, то не переводим
  if((!DictFile->SectionExists(LNG_CONST))||(!DictFile->SectionExists(CODE_CONST)))
  {  NoTranslateGl  = true; uErrors.NoSection=1;}
 //  DictFile->CaseSensitive=true;
  if(NoTranslateGl) LanguageCnt=0;
  if(!NoTranslateGl)
  {
    for (i=0 ;i < LanguageCnt; i++)
      DictItems[i] = new TDictItem ;
    //TWSL[i] = new Widestrings::TWideStringList;
    first[0]=true;
    firstOffset= 1+dictList->Count+1+CodeList->Count+1;
    for(i=0;i<LanguageCnt;i++)
    { //  if(dictList->Values[dictList->Names[i]])
        DictItems[i]->Sorted=false; DictItems[i]->CaseSensitive=true; DictItems[i]->Duplicates=System::Types::dupIgnore;
        DictItems[i]->MenuCaption = dictList->Names[i];
        DictItems[i]->DictName  = dictList->Values[dictList->Names[i]];

        for(int j=0;j<CodeList->Count;j++)
        {  if(CodeList->Values[CodeList->Names[j]]==DictItems[i]->DictName)
          {  DictItems[i]->LangID = StrToInt(CodeList->Names[j]);
            break;
          }
        }
        if( DictItems[i]->LangID == MAIN_LANGUAGE) //формируем словарь с основным языком(сортированная левая часть 1го словаря)
        {
          SourceLngDict=pslSections->Strings[NUM_SLUJ_SECT];
          DictFile->ReadSection( SourceLngDict, (TStringList*)DictItems[i]);//ReadSection считывает только имена
//           заменяем #/[/# на [
          for(k=0;k<DictItems[i]->Count;k++)
          { pos=DictItems[i]->Strings[k].Pos(L"#/[/#");
            if(pos)
            { WSt = DictItems[i]->Strings[k];
              WSt.Delete(pos,5 );
              WSt.Insert(L"[",pos);
              DictItems[i]->Strings[k]= WSt;
            }
            if(AdeptToUn)
            {
              WSt = DictItems[i]->Strings[k];
              if(WSt.SubString(1,1)==RAZD)
                WSt.Delete(1,1);
              if(WSt.SubString(WSt.Length(),1)==RAZD)
                WSt.Delete(WSt.Length(),1);
              DictItems[i]->Strings[k] = WSt;
            }

          }
           // DictItems[i]->Sorted=true;
          DictItems[i]->CustomSort(SortByLeftParts);

        } else          // ОСТАВЛЯЕМ сортированные по левым частям, правые части списков словарей
        {
          DictFile->ReadSectionValues( DictItems[i]->DictName, (TStringList*)DictItems[i]);
//           заменяем #/[/# на [
          for(k=0;k<DictItems[i]->Count;k++)
          { pos=DictItems[i]->Strings[k].Pos(L"#/[/#");
            if(pos)
            { WSt = DictItems[i]->Strings[k];
              WSt.Delete(pos,5 );
              WSt.Insert(L"[",pos);
              DictItems[i]->Strings[k]= WSt;
            }
            if(AdeptToUn) //убирание кавычек
            { pos=DictItems[i]->Strings[k].Pos(L"=");
              WSt = DictItems[i]->Strings[k];
              if(WSt.SubString(1,1)==RAZD)
                WSt.Delete(1,1);
              if(WSt.SubString(pos,1)==RAZD)
                WSt.Delete(pos,1);
              if(WSt.SubString(pos-2,1)==RAZD)
                WSt.Delete(pos-2,1);
              if(WSt.SubString(WSt.Length(),1)==RAZD)
                WSt.Delete(WSt.Length(),1);
              DictItems[i]->Strings[k] = WSt;
            }
          }
          //  DictItems[i]->Sorted=true;
          DictItems[i]->CustomSort(SortByLeftParts);

          DictItems[i]->Sorted=false;
          if(wordCount<0)wordCount=DictItems[i]->Count;

          if(DictItems[i]->Count!=wordCount)
          {i=i-1; LanguageCnt=LanguageCnt-1; uErrors.DifferWordsCount=1; continue;}//если в словаре меньше слов, чем в предыдущем, выкидываем словарь
          for(j=0;j<DictItems[i]->Count;j++)
          {
              len=DictItems[i]->Strings[j].Length();
              pos=DictItems[i]->Strings[j].Pos(L"=")+1;
              DictItems[i]->Strings[j]=DictItems[i]->Strings[j].SubString(pos,len-pos+1);
          }
        }
        first[ 1 ] = true;

        if(i > 0 )
        {
          for( j = 0; ( ( j < DictItems[ 0 ]->Count ) && ( j < DictItems[ i ]->Count ) ); j ++ )
          {
            // Контроль одинаковых написаний левых частей словарей
            if(    DictItems[ i ]->Strings[ j ].SubString( 1, DictItems[ i ]->Strings[ j ].Pos( L"=" ) - 2 )
                != DictItems[ 0 ]->Strings[ j ].SubString( 1, DictItems[ 0 ]->Strings[ j ].Pos( L"=" ) - 2 )
              )
            {
              if(!ErrSL)
              {
                ErrSL = new TStringList;
                ErrSL->Clear();
                ErrSL->Add(firstString);
              }
              if(first[0]){ErrSL->Add("разные левые части словарей, эталонный язык "+DictItems[0]->MenuCaption);first[0]=false;}
              if(first[1]){ErrSL->Add(DictItems[i]->DictName+":" ); first[1]=false;}
              ErrSL->Add( String(L"строка ") +  IntToStr(j+(DictItems[i]->Count+1)*((i>0)?(i-1):i)+firstOffset) +L": "+  DictItems[0]->Strings[j]);
              ErrSL->Add( String(L"строка -> : ")+  DictItems[i]->Strings[j]);
            }
          }
        }
    }
    //контроль, что нет одинаковых фраз в словарях
    first[2]=true;
    SL0 = new TStringList;
    SL0->Sorted=true;  SL0->Capacity ; SL0->CaseSensitive=true; SL0->Duplicates=System::Types::dupIgnore;
    int SLCount;
    for(i=0;i<LanguageCnt;i++)
    {
      SL0->Clear();
      first[3]=true;
      for(j=0;j<DictItems[i]->Count;j++)
      {
        SLCount=SL0->Count;
        SL0->Add(DictItems[i]->Strings[j]);
        if(SLCount==SL0->Count)//дублирующееся слово
        { if(first[2]){first[2]=false;if(!ErrSL){ErrSL = new TStringList;ErrSL->Clear();  ErrSL->Add(firstString);} ErrSL->Add("Одинаковые фразы в словарях:");}
          if(first[3]){first[3]=false;ErrSL->Add( DictItems[i]->DictName +L":"); if(DictItems[i]->LangID==MAIN_LANGUAGE)NoTranslateGl=true; DictItems[i]->LangID=-1; }
          ErrSL->Add(String(L"строка ") +  IntToStr(j+(DictItems[i]->Count+1)*((i>0)?(i-1):i)+firstOffset) +L": "+DictItems[i]->Strings[j]);
        }
      }
   }
   if(!first[2])
   for(i=0;i<LanguageCnt;i++)
   {  //удаляем словари с одинаковыми фразами
      if(DictItems[i]->LangID==-1)
      {
        delete DictItems[i];
        if(i<LanguageCnt)
          for(j=i;j<LanguageCnt-1;j++)
            DictItems[j]=DictItems[j+1];

        i--;
        LanguageCnt--;}
   }
    if(NoTranslateGl)LanguageCnt=0;
    if(LanguageCnt==0)NoTranslateGl=true;
    if((!first[0])||(!first[2]))
    {  uErrors.WordsDup=1;
#ifdef SHOW_ER_LIST
      ShowList((String)Application->ExeName+ L" Ошибки в словарях",ErrSL);
#endif
      SaveListToFile ((String)ExtractFilePath (Application->ExeName)+ WideString(L"TranslateErr_")+ ExtractFileName(Application->ExeName),ErrSL);
    }
  }
}
//--------------------------------------------------------------------------------------------------------------------------------------
TTranslator::~TTranslator()
{
  if(SaveWRD)
  {
     if(FileNameWRD==L"")
      FileNameWRD=ShowSaveWRD(L"*.wrd");
     if((FileNameWRD!=L"")&&(SL_saveWRD->Count))
     {  SL_saveWRD->SaveToFile(FileNameWRD);
        ShowMessage("Фразы сохранены в файл " + FileNameWRD);
     }else ShowMessage("Фразы не сохранены");

  }
  delete pslSections;
  delete SL_saveWRD;
  delete dictList;
  delete CodeList;
  delete DictFile;
//  delete Source;
}
//--------------------------------------------------------------------------------------------------------------------------------------
//добавляет русские строки из ресурсных файлов в список строк
void TTranslator::SaveStringsFromFile( String FromFileName,  TStringList* WSL,TStringList* WCommentSL)
{
  String Ext,NewWord,resStr="",TStr="";
  String WT="",ShortFileName;
  TStringList* SL;
  TStringList* TSL;

 //  Widestrings::TWideStringList* WSL;
  int i,t,kol=0,pos0=0,pos1=0;
  bool DelStr=false;
  bool cont = false;
  bool add;
//  AnsiString Pref="";
  SL=new TStringList;
  SL->Sorted=false; SL->CaseSensitive=true; SL->Duplicates=System::Types::dupIgnore;
  SL->Clear();
  ShortFileName=FromFileName;
  i=ShortFileName.Pos(L"\\");
  while(i)
  { ShortFileName.Delete(1,i);
    i=ShortFileName.Pos(L"\\");
  }
  Ext=FromFileName.SubString(FromFileName.Length()-2,3);
  SL->LoadFromFile((AnsiString)FromFileName);
  if(SL->Count>=1)
  if((SL->Strings[0].SubString(1,2)=="\xfe\xff")||
  (SL->Strings[0].SubString(1,2)=="\xEF\xBB"))
//  (SL->Strings[0].SubString(1,2)=="\xFE\xBB"))
  {ShowMessage("файл "+ FromFileName +" не ANSI, преобразуйте");
    return;
  }
  if(Ext==L"dfm")
  {  for(i=0;i<SL->Count;i++)
     {  NewWord = GetDFMStr(SL->Strings[i]);
        if(!NewWord.IsEmpty())
        {  WSL->Add(NewWord);
          if(WCommentSL)
          {  if(WCommentSL->IndexOfName(NewWord)!=-1)
              WT=WCommentSL->Values[NewWord];
            else WT="";
            WCommentSL->Values[NewWord]= WT + " Ф: "+ShortFileName+"C: "+IntToStr(i)+"; ";
          }
        }
     }
  }
  if((Ext==L"cpp")||(Ext==L"h"))
  {  for(i=0;i<SL->Count;i++)
     {
       //--- обработка /* */-----------------------
        if(!DelStr)resStr="";
        if(!DelStr)//убираем комментарии c //
        { pos1 =  SL->Strings[i].Pos("//");
          if(pos1)SL->Strings[i]=SL->Strings[i].Delete(pos1,SL->Strings[i].Length()-pos1+1);
        }
        pos1=0;//позиции /* И */
        while (SL->Strings[i].Length())
        {
          pos0 = SL->Strings[i].Pos("/*"); //находим есть ли /*
          if((!pos0)&&(!DelStr)){resStr=resStr+SL->Strings[i];SL->Strings[i]="";}
            cont = false;
          while ( (!cont) && pos0 &&(!DelStr) )//находим первую /* не в ковычках. обработанную часть  текста помещаем в resStr, и выкидываем из строки
          { kol=0;
            for(t=1;t<pos0;t++)
            { if((SL->Strings[i].SubString(t,1)=="\"")&&(SL->Strings[i].SubString(t-1,1)!="\\"))kol++;
            }if(kol&&((kol%2)!=0)) //нечетное количество "
            {
              for(t=pos0+1;t<SL->Strings[i].Length();t++)
              {  if((SL->Strings[i].SubString(t,1)=="\"")&&(SL->Strings[i].SubString(t-1,1)!="\\"))
                 break;
              }
              resStr=resStr+SL->Strings[i].SubString(1,t);
              SL->Strings[i]=SL->Strings[i].Delete(1,t);
              pos0=0;
              pos0 = SL->Strings[i].Pos("/*");
           } else
           { resStr=resStr+SL->Strings[i].SubString(1,pos0- 1);
             SL->Strings[i]=SL->Strings[i].Delete(1,pos0-1);
             pos0=1;
             cont=true;
           }
        }
        if(pos0||DelStr) //находим есть ли */ после /* в строке или ищем для завершения блока коментариев в тексте
        pos1 = SL->Strings[i].Pos("*/");
        if(DelStr && (!pos1)) SL->Strings[i]="";//удаляем строку

        if((pos0)&&(pos1) && (!DelStr)) //удаляем блоки в строке
        {  SL->Strings[i]=SL->Strings[i].Delete(pos0,pos1+2-pos0);
          pos0=0; pos1=0;
        }

        if((pos0)&&(!DelStr)){  DelStr=true; SL->Strings[i]=""; //нету завершающей  */ в строке
        }
        if(DelStr && pos1){DelStr=false;
          SL->Strings[i]=SL->Strings[i].Delete(1,pos1+2);
        }
       }
       //--- обработали /* */-----------------------
        if(!DelStr)
            //NewWord = GetCPPStr(resStr);
            GetCPPStr(resStr,WSL,WCommentSL,i,ShortFileName);
        //if((NewWord)&&( NewWord !="")){t=WSL->Count; WSL->Add(NewWord);if(WSL->Count>t+1)WSL->Sort();}
     }
  }
//  if(Ext==L"ppl")
//  {
//    TSL=new TStringList;
//    TSL->Sorted=false; TSL->CaseSensitive=true; TSL->Duplicates=System::Types::dupIgnore;
//    TSL->Clear();
//    ppl_CollectFile(FromFileName,TSL);
//    for(i=0;i<TSL->Count;i++)
//    { add=false;
//      for( t=1;t<=TSL->Strings[i].Length();t++) //смотрим есть ли русские буквы
//        if(RusString.Pos(TSL->Strings[i].SubString(t,1)))add=true;
//     if (add) { WSL->Add(TSL->Strings[i]);}
//
//    }
//    delete TSL;
//  }


//  WSL->SaveToFile(ToFileName);
  //ShowMessage(ResStr);
   //Caption =
}
//--------------------------------------------------------------------------------------------------------------------------------------
//берет значение юникодовой строковой переменной из строкии из ресурса формы
String TTranslator::GetDFMStr(AnsiString AS)
{
   AnsiString NumStr =L"0123456789";
   AnsiString AS0;
   AnsiString CurChar;
   String ResStr="";
   static String SavedString = "";
   static bool sbor = false;
   bool LastSbor;
   int cod;
   int pos;
   int t,i;
   //wchar_t wc[100];
   bool notNum=false;
   AS.Trim();
  if( AS.Length())
  {
   LastSbor = sbor;
   sbor = false;
   if(AS.Pos("=")!=0)
   {  AS=AS.Delete(1,AS.Pos("="));
      sbor = true;
   }
   if((sbor||LastSbor)&&(AS.Length()>1)) //иначе строка вида Текст =, -> смотрим cлед строку
   {  if(AS.SubString(AS.Length(),1)=="+")
      sbor = true;
      else
      {
        sbor = false;
      }
   }

    pos=AS.Pos("#");//есть что перевоодить:) аналог на проверки на русские буквы

    if(sbor||LastSbor||pos)
      for(i=1;i<=AS.Length();i++)
      { CurChar=AS.SubString(i,1);
        if(CurChar=="#")
        {
          AS0 = "";
          notNum=false;
          while((!notNum)&&(AS0.Length()<4)&&(i<=AS.Length()))
          {  if(NumStr.Pos(AS.SubString(i+1,1))==0)
              notNum = true;
            else
            {
            AS0 = AS0 + AS.SubString(i+1,1);
            i++;
            }
          }
          if(AS0.Length()>0)cod=StrToInt(AS0);
          ResStr=ResStr+(String)((wchar_t)(cod));
        }
        if(CurChar=="'")
        {
          if(i<=(AS.Length()-1)){i++;CurChar=AS.SubString(i,1);}
          while((CurChar!="'")&&(i<=AS.Length()-1))
          {
            ResStr=ResStr+(String)(CurChar);
            i++;
            CurChar=AS.SubString(i,1);
          }
        }
      }
   if(sbor)
   {
    SavedString =SavedString+ResStr;
    ResStr="";
   }else
   if(LastSbor){ResStr=SavedString+ResStr;SavedString = "";}
    ResStr=AdeptRusWord(ResStr);
  }
   return ResStr;
}
//---------------------------------------------------------------------------
//берет значение русской строковой переменной из строки из исходника на С
void TTranslator::GetCPPStr(AnsiString AS, TStringList* WS, TStringList* WCommentSL, int Index,String ShortFileName)
{
//   AnsiString NumStr =L"0123456789";
   AnsiString AS0;
   AnsiString CurChar,CurChar0;
   String ResStr="",BufStr="",WT="";
   int cod;
   bool add=false;
   int pos;
   int t,i;//,beg;
   //wchar_t wc[100];
   AS.Trim();
   pos=AS.Pos("//");
   if(pos)
     AS.Delete(pos,AS.Length()-pos+1);
   pos=AS.Pos("\"");
   if(pos)
   for(i=pos;i<AS.Length();i++)
   {      CurChar=AS.SubString(i,1);
          if(i>2)
          CurChar0=AS.SubString(i-1,1);
          else CurChar0="";
         //  beg=ResStr.Length();
          if((CurChar=="\"")&&(CurChar0!="\\"))
          {  if(ResStr!=L""){WS->Add(ResStr);ResStr="";}
            i++;
            CurChar=AS.SubString(i,1);
            if(i>2)
            CurChar0=AS.SubString(i-1,1);
             else CurChar0="";
            add=false; BufStr="";
            while((!((CurChar=="\"")&&(CurChar0!="\\")))&&(i<AS.Length()))
            {
              BufStr=BufStr+CurChar;
              if(RusString.Pos(CurChar))
                add=true;
              i++;
              if(i>2)
                CurChar0=AS.SubString(i-1,1);
              else CurChar0="";
              CurChar=AS.SubString(i,1);
            }
            if(add)ResStr=ResStr+BufStr;
          }
          //ResStr=AS.SubString(pos,i-pos); //ResStr+(String)(CurChar);

   }
   ResStr=AdeptRusWord(ResStr);
   if(ResStr!=L"")
   {WS->Add(ResStr);
    if(WCommentSL)
    {  if(WCommentSL->IndexOfName(ResStr)!=-1)
      WT=WCommentSL->Values[ResStr];
      else WT="";
      WCommentSL->Values[ResStr]= WT + " Ф: "+ShortFileName+"C: "+IntToStr(Index)+"; ";
    }
   }

  // return ResStr;
}

//---------------------------------------------------------------------------
//выводит на форму с мемо  список строк
void TTranslator::ShowList(String ACaption, TStringList* sl)
 {
  TForm *fm;
  TMemo *me;
  int i;

  fm=new TForm(Application);
  //fm= new TForm(Application);
  fm->WindowState=wsMaximized; fm->Caption=ACaption;
  me = new TMemo(fm); me->Parent=fm; me->Font->Name ="Courier New"; me->Align=alClient; me->WantTabs=false; me->WantReturns=true; me->ScrollBars=ssBoth;
  for (i=0;i<sl->Count;i++) me->Lines->Add(sl->Strings[i]);
  fm->OnShow=NULL;
  fm->ShowModal();
  fm->Destroying();
}
//------------------------------------------------------------------------------
//сохраняет список строк в файл
void TTranslator::SaveListToFile(String FileName, TStringList* sl)
 {
    String FullFileName;
    int i=0;
    FullFileName =FileName;
    while((i++<3)&&(FullFileName.SubString(FullFileName.Length(),1)!=L".")){FullFileName.Delete(FullFileName.Length(),1);}
    if(FullFileName.SubString(FullFileName.Length(),1)!=L".")
      FullFileName=FullFileName+".txt";
    else
        FullFileName=FullFileName+"txt";
    sl->SaveToFile(FullFileName);
}

//---------------------------------------------------------------------------
//выводит окно о сохраняемом файле
String TTranslator::ShowSaveWRD(String Ext)
 {
  TForm *fm;
  TSaveDialog *SaveDialog;
  String FileName=L"";
  int i;

  fm=new TForm(Application);
  fm->WindowState=wsMinimized;
  fm->Caption="SaveDlg";
  SaveDialog = new TSaveDialog(fm);// SaveDialog->Parent=fm; SaveDialog->Font->Name ="Courier New"; SaveDialog->Align=alClient; me->WantTabs=false; me->WantReturns=true; me->ScrollBars=ssBoth;
  SaveDialog->DefaultExt=Ext;
  SaveDialog->Filter=String(L"files (") + Ext +String(L")|") +Ext;
  if(SaveDialog->Execute())
    FileName=SaveDialog->FileName;
  fm->Destroying();
  return FileName;

}
//--------------------------------------------------------------------------------------------------------------------------------------
//установка нового языка для перевода, в этот момент переводятся все созданные формы
void TTranslator::SetLanguage(int CodeLng)
{
  int i,sCurrentLng;

  if (!CurrentLng)CurrentLng=MAIN_LANGUAGE;
  if (!CodeLng)CodeLng=MAIN_LANGUAGE;
  if (CurrentLng == CodeLng) //формы уже переведены на данный язык
    return;
  newLng=CodeLng;
  for(i=0;i<Screen->FormCount;i++)
  { if((dynamic_cast<TForm *>(Screen->Forms[i]))!=NULL)
    { sCurrentLng=CurrentLng;
      TranslateForm((TForm *)Screen->Forms[i],&sCurrentLng);
    }
  }
  CurrentLng=CodeLng;
}
//---------------------------------------------------------------------------------
//формирование массивов доступных языков и их названий
int TTranslator::GetLanguages(String *languages, int *CodePages, int numLng)
{  //int res=0;
   int i;
   if(numLng>=LanguageCnt)
   for(i=0;i<LanguageCnt;i++)
   {if(languages!=NULL)languages[i]=DictItems[i]->MenuCaption;
    if(CodePages!=NULL)CodePages[i]=DictItems[i]->LangID;
   }

  return LanguageCnt;
}
//-------------------------------------------------------------------
//возвращает код языка по его названию
int TTranslator::GetCodePage(String language)
{  int res=0,i;
   int LngLenth=language.Length();

   for(i=1;i<=LngLenth;i++)
   {
      if(language.SubString(i,1)==String( L"&" ) )language.Delete(i,1);
      if(language.SubString(i,1)==L"&")i++;

   }
  for(int j=0;j< LanguageCnt;j++)
    if(DictItems[j]->MenuCaption==language)
      res= DictItems[j]->LangID;
   return res;
}
//-------------------------------------------------------------------
//сохранение формы
void __fastcall TTranslator::saveForm(TForm *pForm)
{
//  int i,MainInd;
  GetComponentsInfo( pForm, (TDictItem*)SL_saveWRD );
//  for(i=0;i<LanguageCnt;i++)
//  {
//    if(DictItems[i]->LangID==MAIN_LANGUAGE)
//      MainInd=i;
//  }
//  for( i=0;i<p->Count;i++)
//  { if( (DictItems[MainInd]->IndexOf(p->Strings[i]))==-1)
//     AddIni(p->Strings[i]);
//  }
//  DictFile->UpdateFile();
}
//-------------------------------------------------------------------
void TTranslator::SetTranslateLists(int curLng)
{  int i,keyI,valI,len,pos;
   if( curLng==0)curLng=MAIN_LANGUAGE;
   if( newLng==0)newLng=MAIN_LANGUAGE;
   if( curLng!=newLng)
   {
      if(pKeyList)
      { if(pKeyList->LangID==MAIN_LANGUAGE)
        {pKeyList=NULL; pValueList=NULL;}//не была выделенна память, ссылка на основной список
          else{ delete pKeyList; pKeyList=NULL; delete pValueList; pValueList=NULL; }//был создан новый список
      }

      if(curLng==MAIN_LANGUAGE)//русско-новый словарь
      {  //SetRusNewList();
        for(i=0;i<LanguageCnt;i++)
        { if(DictItems[i]->LangID==MAIN_LANGUAGE)
          {
            pKeyList = DictItems[i];
          }
          if(DictItems[i]->LangID==newLng)
            pValueList = DictItems[i];
        }
      }else //текуще-новый словарь
      {   keyI=-1;valI=-1;
        for(i=0;i<LanguageCnt;i++)
        {  if(DictItems[i]->LangID==curLng)
          keyI=i;
          if(DictItems[i]->LangID==newLng)
          valI=i;
        }
        if(valI==-1){newLng = curLng; return;}
//        if((keyI==-1))||(valI==-1))return;
        if(!pKeyList)
        {   pKeyList = new TDictItem;
            pKeyList->Sorted=false; pKeyList->CaseSensitive=false; pKeyList->Duplicates=System::Types::dupAccept;
            pKeyList->Clear();pKeyList->LangID=-1;
        }
        if(!pValueList)
        {   pValueList = new TDictItem;
            pValueList->Sorted=false; pValueList->CaseSensitive=false; pValueList->Duplicates=System::Types::dupAccept;
            pValueList->Clear();pValueList->LangID=-1;
        }
        if((pKeyList->LangID!=curLng)||(pValueList->LangID!=newLng))//создаем новые списки для перевода
        {
            pValueList->Sorted=false;pValueList->Clear();pValueList->LangID=-1;//ОБНУЛЯЕМ СПИСКИ
            pKeyList->Sorted=false;pKeyList->Clear();pKeyList->LangID=-1;
            for(i=0;i<DictItems[keyI]->Count;i++)//склеиваем списки с текущим и новым языками
              pKeyList->Add(DictItems[keyI]->Strings[i]+L"="+DictItems[valI]->Strings[i]);
            pKeyList->CustomSort(SortByLeftParts); //сортируем по текущему языку
            pKeyList->Sorted=false;
          for(i=0;i<pKeyList->Count;i++)    //разлепляем списки
          {
              len=pKeyList->Strings[i].Length();
              pos=pKeyList->Strings[i].Pos(L"=")+1;
              pValueList->Add(pKeyList->Strings[i].SubString(pos,len-pos+1));
              pKeyList->Strings[i]=pKeyList->Strings[i].SubString(1,pos-2);
          }
          pKeyList->LangID=DictItems[keyI]->LangID;
          pKeyList->MenuCaption=DictItems[keyI]->MenuCaption;
          pKeyList->DictName=DictItems[keyI]->DictName;
          pValueList->LangID=DictItems[valI]->LangID;
          pValueList->MenuCaption=DictItems[valI]->MenuCaption;
          pValueList->DictName=DictItems[valI]->DictName;
        }
      }
    }
}
//-------------------------------------------------------------------
void TTranslator::TranslateForm(TForm *pForm,int* curLng)
{
    TMenuItemAutoFlag MnItmAutoFlag = maManual;

   if(SaveWRD)saveForm(pForm);
   if( NoTranslateGl)return;
   if (curLng == NULL) {curLng = new int; *curLng=0;}
   if( *curLng==0)*curLng=MAIN_LANGUAGE;
   if( newLng==0)newLng=MAIN_LANGUAGE;
//   if((*curLng==MAIN_LANGUAGE) && save)//для сохранения если русский
//      saveForm(pForm);
   SetTranslateLists(*curLng);
   if( *curLng!=newLng)
   {
  //    PutComponentsInfo( pForm, pKeyList, pValueList );
        if( pForm->Menu != NULL )
        {
          MnItmAutoFlag = pForm->Menu->AutoHotkeys;
          pForm->Menu->AutoHotkeys = maManual;
        }
        TranslateControl((TWinControl*) pForm, pKeyList, pValueList );
        if( pForm->Menu != NULL )
        {
          pForm->Menu->AutoHotkeys = MnItmAutoFlag;
        }
      *curLng = newLng;
   }
}
//-------------------------------------------------------------------
void TTranslator::SaveMainList( String filename)
{
  if( NoTranslateGl)return;
  for(int i=0;i<LanguageCnt;i++)
  {
    if(DictItems[i]->LangID==MAIN_LANGUAGE)
    DictItems[i]->SaveToFile(filename);
  }
}
//-------------------------------------------------------------------
void TTranslator::TranslateStringList( TStringList * ws, int* curLng)
{  int i,Ind,MainInd;
   if(SaveWRD)
   { for(i=0;i<ws->Count;i++)
      SL_saveWRD->Add(AdeptRusWord(ws->Strings[i]));
   }

     if( NoTranslateGl)return;
   if( *curLng==0)*curLng=MAIN_LANGUAGE;
   if( newLng==0)newLng=MAIN_LANGUAGE;
   SetTranslateLists(*curLng);
   if( *curLng!=newLng)
   {
      for(i=0;i<ws->Count;i++)//чему равен индекс ""??? работает, если -1
      {
        Ind= pKeyList->IndexOf(ws->Strings[i]);
        if(Ind!=-1)
        {
            ws->Strings[i]=pValueList->Strings[Ind];
        }
      }
      *curLng = newLng;
   }

//   {  for(i=0;i<LanguageCnt;i++)
//      {
//        if(DictItems[i]->LangID==MAIN_LANGUAGE)
//        MainInd=i;
//      }
//      for(i=0;i<ws->Count;i++)
//      if(DictItems[MainInd]->IndexOfName(ws->Strings[i])==-1)
//        AddIni(AdeptRusWord(ws->Strings[i]));
//      DictFile->UpdateFile();
//   }
}
//-------------------------------------------------------------------
int TTranslator::AddStringListToDict( TStringList * ws)
{  int i,MainInd, cnt=0;
   String  newWord;
   if( NoTranslateGl)return 0;
   {  for(i=0;i<LanguageCnt;i++)
      {
        if(DictItems[i]->LangID==MAIN_LANGUAGE)
        MainInd=i;
      }
      for(i=0;i<ws->Count;i++)
      {
        newWord = AdeptRusWord(ws->Strings[i]);
        if(!(newWord.IsEmpty()))
        if(DictItems[MainInd]->IndexOf(newWord)==-1)
        {
          AddIni(newWord);
          cnt++;
        }
      }
      DictFile->UpdateFile();
   }
   return cnt;
}
//-------------------------------------------------------------------
void TTranslator::TranslateFile(String TrFileName)
{
  TIniFile*  TrDictFile= new TIniFile(TrFileName);
  int i, j,k,t,DupIndex;
  unsigned short buf = 0xfeff; //символ, указывающий на то, что данный файл формата unicode
  String  dictName;
  TStringList* SectionsNames;
  TStringList* CurDictList;
  TStringList* TrCurDictList;
  CurDictList= new TStringList;
  TrCurDictList= new TStringList;
  SectionsNames = new TStringList;
  SectionsNames->Clear();
  CurDictList->Clear();
  TrCurDictList->Clear();

  TMemoryStream *SF = new TMemoryStream;
  SF->Write(&buf,2);
  if(TrDictFile->SectionExists(LNG_CONST))
  { TrCurDictList->Add(String(L"[")+String(LNG_CONST)+String(L"]"));
    TrDictFile->ReadSectionValues(LNG_CONST,CurDictList);
    TrCurDictList->SaveToStream(SF);
    CurDictList->SaveToStream(SF);
  }
  TrCurDictList->Clear();
  CurDictList->Clear();
  if(TrDictFile->SectionExists(CODE_CONST))
  { TrCurDictList->Add(String(L"[")+String(CODE_CONST)+String(L"]"));
    TrDictFile->ReadSectionValues(CODE_CONST,CurDictList);
    TrCurDictList->SaveToStream(SF);
    CurDictList->SaveToStream(SF);
  }
  TrCurDictList->Clear();
  CurDictList->Clear();
  TrDictFile->ReadSections(SectionsNames);
  for(k=NUM_SLUJ_SECT;k<SectionsNames->Count;k++)
  { dictName=SectionsNames->Strings[k];
    TrDictFile->ReadSectionValues( dictName, TrCurDictList);
    if(DictFile->SectionExists(dictName))
    {  DictFile->ReadSectionValues( dictName, CurDictList);
       for(t=0; t<TrCurDictList->Count; t++)
       {
          DupIndex=CurDictList->IndexOfName(TrCurDictList->Names[t]);
          if(DupIndex!=-1)
            if((CurDictList->Names[DupIndex]!=CurDictList->Values[CurDictList->Names[DupIndex]])&&(CurDictList->Names[DupIndex]!=L"")
              &&(TrCurDictList->Values[TrCurDictList->Names[t]]!=CurDictList->Values[CurDictList->Names[DupIndex]]) )
            {  if((TrCurDictList->Names[t]==TrCurDictList->Values[TrCurDictList->Names[t]])||(TrCurDictList->Names[t]==L""))//заменяем автоматически
                TrCurDictList->Values[TrCurDictList->Names[t]]=CurDictList->Values[CurDictList->Names[DupIndex]];
              else //cпрашиваем, на что заменить
                 if(OnSelTrString)
                 TrCurDictList->Values[TrCurDictList->Names[t]] =  OnSelTrString(dictName,TrCurDictList->Names[t],CurDictList->Values[CurDictList->Names[DupIndex]],TrCurDictList->Values[TrCurDictList->Names[t]]);
            }
       }
    }
   CurDictList->Clear();
   CurDictList->Add(String(L"[")+String(dictName)+String(L"]"));
   CurDictList->SaveToStream(SF);
   TrCurDictList->SaveToStream(SF);
 }
  CopyFileW(TrFileName.w_str(),(TrFileName+L".bak").w_str(),false);
  DeleteFile(TrFileName);
  SF->SaveToFile(TrFileName);
}
//----------------------------------------------------------------
String TTranslator::TranslateStringConst(String ws,bool RN)
{
   int curLng,MainInd,Ind,i;
   String AddStr = L"";

   if(SaveWRD)
   {
//      for(i=0;i<LanguageCnt;i++)
//      {
//        if(DictItems[i]->LangID==MAIN_LANGUAGE)
//        MainInd=i;
//      }
//      if(DictItems[MainInd]->IndexOfName(ws)==-1)
       AddStr=AdeptRusWord(ws);
        if(ws!=L"")
        {
//          if(AddStr==L"")ShowMessage("Не разрешенные символы в фразе: '"+ ws+"' -не добавленна");
//          else
           if(AddStr!=L"")
          {
//              AddIni(AdeptRusWord(ws));
                SL_saveWRD->Add(AdeptRusWord(ws));
                if((AddStr!=ws)&&(!RN))ShowMessage("Выставьте параметр RN для фразы'"+ ws+"'");
          }
        }

//      DictFile->UpdateFile();
   }

   if( NoTranslateGl)return ws;
  // TStringList *pCurDictList;//указатель на лист со словарем перевода
   curLng=MAIN_LANGUAGE;
   if( newLng==0)newLng=MAIN_LANGUAGE;
//   if((*curLng==MAIN_LANGUAGE) && save)//для сохранения если русский
//      saveForm(pForm);
   SetTranslateLists(curLng);
   if( curLng!=newLng)
   {
     if(RN||RNAlwaysOn){Ind= pKeyList->IndexOf(AdeptWord(ws));}
     else
      Ind= pKeyList->IndexOf(ws);
     if((Ind!=-1)&&(pValueList!=NULL))
       ws=pValueList->Strings[Ind];
     if(RN||RNAlwaysOn)ws=DeleteRN(ws);

   }
   return ws;
}

//---------------------------------------------------------------------
int TTranslator::TranslateString(String *ws, int curLng,bool RN)
{
   int MainInd,Ind,i;
   String AddStr;
   if(SaveWRD)
   {
//      for(i=0;i<LanguageCnt;i++)
//      {
//        if(DictItems[i]->LangID==MAIN_LANGUAGE)
//        MainInd=i;
//      }
//      if(DictItems[MainInd]->IndexOfName(*ws)==-1)
       AddStr=AdeptRusWord(*ws);
      if(*ws!=L"")
      {
//          if(AddStr==L"")ShowMessage("Не разрешенные символы в фразе: '"+ *ws+"' -не добавленна");
//          else
          if(AddStr!=L"")
          {
            SL_saveWRD->Add(AdeptRusWord(*ws));
//          AddIni(AdeptRusWord(*ws));
            if((AddStr!=*ws)&&(!RN))ShowMessage("Выставьте параметр RN для фразы'"+ *ws+"'");
          }
      }

   }
   if( NoTranslateGl)return curLng;
   if( newLng==0)newLng=MAIN_LANGUAGE;
   if( curLng==0)curLng=MAIN_LANGUAGE;
   SetTranslateLists(curLng);
   if( curLng!=newLng)
   {
     if(RN||RNAlwaysOn){Ind= pKeyList->IndexOf(AdeptWord(*ws));}
     else
      Ind= pKeyList->IndexOf(*ws);
     if(Ind!=-1)
       *ws=pValueList->Strings[Ind];
     if(RN||RNAlwaysOn)*ws=DeleteRN(*ws);

   }

//      DictFile->UpdateFile();



    return  newLng;
}
//--------------------------------------------------------------------------------
String TTranslator::AdeptWord(String newWord)  //проверяет и исправляет строку
{
   int posRN;

  posRN=newWord.Pos("=");
  while(posRN)
  { newWord.Delete(posRN,1);
    newWord.Insert("#/eql/#",posRN);
    posRN=newWord.Pos("=");
  }
  posRN=newWord.Pos("\r\n");
  while(posRN)
  {  newWord.Delete(posRN,2);
    newWord.Insert("\\r\\n",posRN);
    posRN=newWord.Pos("\r\n");
  }

  return newWord;
}

String TTranslator::AdeptRusWord(String newWord)  //проверяет и исправляет строку
{ bool add=false;
//  int posSp=1;
//  int newWordLenght;
//  int posBackSp;
  int posRN;

//  newWordLenght = newWord.Length();
//  posBackSp =  newWordLenght;
  for(int t=1;t<=newWord.Length();t++) //смотрим есть ли русские буквы
    if(RusString.Pos(newWord.SubString(t,1))){add=true;break;}
//  //смотрим нет ли [ в начале и закрывающей ] в конце
//  //пропускаем пробелы
//  while(posSp<newWordLenght)
//  { if(newWord.SubString(posSp,1)==L" ")
//      posSp++;
//    else break;
//  }
//  while(posBackSp>1)
//  { if(newWord.SubString(posBackSp,1)==L" ")
//      posBackSp--;
//    else break;
//  }
//  if( (newWord.SubString(posSp,1)==L"[") &&
//      (newWord.SubString(posBackSp,1)==L"]") )
//  {  //newWord.Delete(posSp,1);newWord.Insert(L"(",posSp);
//    //newWord.Delete(posBackSp,1);newWord.Insert(L")",posBackSp);
//     add=false;
//  } //add=false;
 if(add)
 {
  posRN=newWord.Pos("=");
  while(posRN)
  { newWord.Delete(posRN,1);
    newWord.Insert("#/eql/#",posRN);
    posRN=newWord.Pos("=");
  }
  posRN=newWord.Pos("\r\n");
  while(posRN)
  {  newWord.Delete(posRN,2);
    newWord.Insert("\\r\\n",posRN);
    posRN=newWord.Pos("\r\n");
  }

  return newWord;
  }
  return "";
}

//-----------------------------------------------------------
String TTranslator::DeleteRN(String newWord)  //заменяет//r//n на /r/n
{ int posNR;
//  posNR=newWord.Pos("\\r\\n");
    posNR=newWord.Pos("\\r\\n");
  while(posNR)
  {  newWord.Delete(posNR,4);
    newWord.Insert("\r\n",posNR);
    posNR=newWord.Pos("\\r\\n");
  }
  posNR=newWord.Pos("#/eql/#");
  while(posNR)
  {  newWord.Delete(posNR,7);
    newWord.Insert("=",posNR);
    posNR=newWord.Pos("#/eql/#");
  }
  return newWord;
}
//--------------------------------------------------------------------------------
void TTranslator::AddIni(String newWord)  //добавляет строку во все словари
{ String redWord;
  redWord = newWord;
  int pos, posSp = 1;
  // заменяем [ на #/[/#
  pos=redWord.Pos(L"[");
  if(pos)
  {
    while(posSp<(redWord.Length()-1))
    { if(redWord.SubString(posSp,1)==L" ")
        posSp++;
      else break;
    }
    if(redWord.SubString(posSp,1)==L"[")
    {
        redWord.Delete(posSp,1 );
        redWord.Insert(L"#/[/#",posSp);
    }
  }
  //---конец замены--
  for(int j=NUM_SLUJ_SECT;j<pslSections->Count;j++)
  {          //if(p->Names[i].c_bstr()
      DictFile->WriteString( pslSections->Strings[j],redWord,newWord );
  }
}
//----------------------------------------------------------------
//String TTranslator::ppl_ShortGroupTitle(String Str)
//{
//  int iPos = Str.Pos('@');
//  if (iPos) return Str.SubString(1, iPos - 2);
//  else return Str;
//}

//******************************************************************************
//void TTranslator::ppl_CollectStr(String Str, TStringList* slDictionary)
//{
//  String ValueStr;
//  TPPLStrList *mslSubStrList, *mslSubSubStrList;
//  mslSubStrList = new TPPLStrList(';');
//  mslSubSubStrList = new TPPLStrList(',');
//  mslSubStrList -> DelimitedText = Str;
//  for (int i = 0; i < mslSubStrList -> Count; i++) {
//    mslSubSubStrList -> DelimitedText = mslSubStrList -> Strings[i];
//    for (int j = 0; j < mslSubSubStrList -> Count; j++)
//      slDictionary -> Add(ppl_ShortGroupTitle(mslSubSubStrList -> Strings[j].Trim()));
//  }
//  delete mslSubSubStrList; delete mslSubStrList;
//}
////----------------------------------------------------------------
//void TTranslator::ppl_CollectFile(String File, TStringList* slDictionary)
////{   TStringList * SL;
////    int i;
////    SL= new TStringList;  SL->Clear();
////    SL->LoadFromFile(File);
////    for(i=0;i<SL->Count;i++);
////     ppl_CollectStr(SL->Strings[i], slDictionary);
////    delete SL;
//{
//  wifstream wfin;
//  IMBUE_NULL_CODECVT(wfin);
//  wfin.open(((AnsiString)File).c_str(), ios::in | ios::binary);
//  if (!wfin) return;
//
//  const max_str_len = 32768;
//  wchar_t* str = new wchar_t[max_str_len];
//  do {
//    wfin.getline(str, max_str_len);
//    str[max_str_len - 1] = '\0';
//    ppl_CollectStr(str, slDictionary);
//  } while (!wfin.eof());
//  delete[] str;
//
//}
//-------------------------------------------------------------------------------------
void TTranslator::SaveRusStringsToFile(bool Save,String FileName)
{
  SaveWRD = Save;
  FileNameWRD = FileName;
}
//-------------------------------------------------------------------------------------
int TTranslator::GetComponentsInfo( TForm *pForm, TDictItem *pStrList )
{
  int i = 0, j = 0;
  int ValueI;
  AnsiString  propName;
  String propValue;
  int nComponentCount = 0;
  TMenuItemAutoFlag MnItmAutoFlag = maManual;
  int nPropCount,nPropCount1;
  int WordsCount=0;

  nComponentCount = 0;

//берем все, что можно
 Typinfo::TTypeKinds SupportKinds, SupportKinds1;
         SupportKinds<<  tkWString; // << tkUnknown << tkInteger << tkChar << tkEnumeration <<
         SupportKinds1 << tkClass;
           //tkFloat <<  tkString << tkSet << tkClass << tkMethod << tkWChar << tkLString << tkWString << tkVariant << tkArray << tkRecord << tkInterface << tkInt64 << tkDynArray;
  Typinfo::TPropList pList,pList1;

  if( ( !pForm ) || ( !pStrList))
  {
    return 0;
  }

  if( pForm->Menu != NULL )
  {
    MnItmAutoFlag = pForm->Menu->AutoHotkeys;
    pForm->Menu->AutoHotkeys = maManual;
  }
  if(pForm->Caption!=L"")
  {  if( AdeptRusWord( pForm->Caption ) == pForm->Caption )
    { pStrList->Add(pForm->Caption);
      WordsCount++;
    }// else ShowMessage("Не добавлено: "+ pForm->Caption);
  }
  if(pForm->Caption!=L"")
  {  if( AdeptRusWord( pForm->Hint ) == pForm->Hint )
    { pStrList->Add(pForm->Hint);
      WordsCount++;
    } //else ShowMessage("Не добавлено: "+ pForm->Hint);
  }
  nComponentCount = pForm->ComponentCount;
  for( i = 0; i < nComponentCount; i ++ )
  {  //получаем список свойств
    nPropCount = GetPropList((Typinfo::PTypeInfo)(pForm->Components[ i ]->ClassInfo()),
                                 SupportKinds,
                                ((Typinfo::PPropList)(&pList)));

    for( j = 0; j < nPropCount;  j++)
    {  //propName = pList[j]->Name;
      propValue=GetWideStrProp(pForm->Components[ i ],pList[j]);
      if( !propValue.IsEmpty() )
      {
        if(propValue!=L"")
        {
          propValue = AdeptRusWord( propValue );
          if(propValue!=L"")
          //if( AdeptRusWord( propValue ) == propValue )
          {
            pStrList->Add(propValue);
            WordsCount++;
          }// else ShowMessage("Не добавлено: "+ propValue);
        }
      }
    }
  }
  if( pForm->Menu != NULL )
  {
    pForm->Menu->AutoHotkeys = MnItmAutoFlag;
  }
  return WordsCount;
}
//---------------------------------------------------------------------------
int TTranslator::TranslateWord( TDictItem *pKeyStrList,TDictItem *pValStrList,String *TrWord )
{
  int ValueI=-1;
  String tWS = L"";

  if( ( pKeyStrList != NULL ) && ( pValStrList != NULL ) && ( TrWord != NULL ) )
  {
    tWS = *TrWord;
    if( !tWS.IsEmpty() )
    {  tWS = AdeptWord(tWS);
       ValueI=pKeyStrList->IndexOf( tWS );
       if(ValueI!=-1)
       {
          tWS= pValStrList->Strings[ ValueI ];
          tWS = DeleteRN(tWS);
          *TrWord =  tWS;
       }
    }
  }

  return ValueI;
}
//---------------------------------------------------------------------------
void TTranslator::VirtualSTreeTr(TDictItem *pKeyStrList,TDictItem *pValStrList, System::TObject* pCurObject)
{
#ifdef VTREE
    String tWS = L"";
    int j = 0;

    if( ((AnsiString)pCurObject->ClassName()) == "TVirtualStringTree" )
    {
      for( j = 0; j < ((TVirtualStringTree *)pCurObject)->Header->Columns->Count; j ++ )
      {
        tWS = ((TVirtualStringTree *)pCurObject)->Header->Columns->Items[j]->Text;
        if( TranslateWord( pKeyStrList, pValStrList, (String *)&tWS ) != -1 )
        {
          ((TVirtualStringTree *)pCurObject)->Header->Columns->Items[j]->Text = tWS;
        }
      }
    }
#endif
}
//----------------------------------------------------------------------------------------------------
void __fastcall TTranslator::TranslateStrings(TDictItem *pKeyStrList,TDictItem *pValStrList, System::TObject* pCurObject)
{
    TStrings* Tsl=NULL;
    int SavedItemIndex=-2,j,k;
    String tWS;
    AnsiString ClassName;
    ClassName = pCurObject->ClassName();
 #ifdef VTREE
    VirtualSTreeTr(pKeyStrList,pValStrList,pCurObject);
//    if(ClassName=="TaTreeEdit")
//      if(dynamic_cast<TControl *>(pCurObject))
//        for(j=0;j<((TControl*)pCurObject)->ComponentCount;j++)
//           VirtualSTreeTr(pKeyStrList,pValStrList,(TObject*)(((TControl*)pCurObject)->Components[j]));
#endif
    if(ClassName=="TListView")
    {
      for(j=0;j<((TListView*)pCurObject)->Columns->Count;j++)
      {   tWS=((TListView*)pCurObject)->Columns->Items[j]->Caption;
          if(TranslateWord(pKeyStrList,pValStrList, (String*)&tWS)!=-1)
            ((TListView*)pCurObject)->Columns->Items[j]->Caption=tWS;
      }
    }
    else
      if(ClassName=="TStringGrid")
      {
        for(j=0;j<((TStringGrid*)pCurObject)->ColCount;j++)
        {
          for(k=0;k<((TStringGrid*)pCurObject)->RowCount;k++)
          {
            tWS=((TStringGrid*)pCurObject)->Cells[j][k];
            if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
            {
              ((TStringGrid*)pCurObject)->Cells[j][k]=tWS;
            }
          }
        }
      }
    else
      if( ClassName == "TTreeView" )
      {
        for( j = 0; j < ((TTreeView *)pCurObject)->Items->Count; j ++ )
        {
          tWS = ((TTreeView *)pCurObject)->Items->Item[ j ]->Text;
          if( TranslateWord( pKeyStrList, pValStrList, (String *)&tWS ) !=-1 )
          {
            ((TTreeView *)pCurObject)->Items->Item[ j ]->Text = tWS;
          }
        }
      }
    else
           if(ClassName=="TRichEdit")
           { //if(propClassName=="Lines")
             Tsl=((TRichEdit*)pCurObject)->Lines;
           }else
           if((ClassName=="TComboBox") || (ClassName=="TMComboBox"))
           { //if(propClassName=="Items")
             Tsl=((TComboBox*)pCurObject)->Items;
             SavedItemIndex=((TComboBox*)pCurObject)->ItemIndex;
           }else
           if(ClassName=="TCheckListBox")
           {// if(propClassName=="Items")
             Tsl=((TCheckListBox*)pCurObject)->Items;
             SavedItemIndex=((TCheckListBox*)pCurObject)->ItemIndex;
           }else
           if(ClassName=="TRadioGroup")
           {  //if(propClassName=="Items")
              Tsl=((TRadioGroup*)pCurObject)->Items;
              SavedItemIndex=((TRadioGroup*)pCurObject)->ItemIndex;
           }
//           else
//           if(ClassName=="TMemo")
//           {  if(propClassName=="Lines")
//              Tsl=((TMemo*)pCurObject)->Lines;
//           }else
//           NewClassList->Add(ClassName);
//           if(ClassName=="TStringGrid")
//           {  if(propClassName=="Rows")
//              Tsl=((TStringGrid*)pCurObject)->Rows;
//           }
           if(Tsl)
           for(k=0;k<Tsl->Count;k++)
           { tWS = Tsl->Strings[k];
             if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
                Tsl->Strings[k]= tWS;
           }
          if(SavedItemIndex!=-2)
          if((ClassName=="TComboBox") || (ClassName=="TMComboBox"))
          ((TComboBox*)pCurObject)->ItemIndex= SavedItemIndex;
          if(ClassName=="TCheckListBox")
          ((TCheckListBox*)pCurObject)->ItemIndex =SavedItemIndex;
          if(ClassName=="TRadioGroup")
          ((TRadioGroup*)pCurObject)->ItemIndex =SavedItemIndex;
}
//-------------------------------------------------------------------------
void __fastcall TTranslator::TranslateControl( TControl *pCtrl, TDictItem *pKeyStrList,TDictItem *pValStrList )
{
  int i = 0, j = 0;//,SavedItemIndex;
//  int Ccount;
    AnsiString  propName;//,propClassName,propTypeName,ClassName,fileClassNames;
    String propValue;//,tWS;
//  TStrings* Tsl;
//  TStringList *NewClassList=NULL;
//  NewClassList=new  TStringList;
//  NewClassList->Clear();
//  NewClassList->Sorted=true;
//  NewClassList->Duplicates=System::Types::dupIgnore;
//  int nStringsCount[3], nClassCount[3],
    int nStringsCount;
    int nComponentCount,nControlCount;
//  TMenuItemAutoFlag MnItmAutoFlag = maManual;
////  int nPropCount,nPropCount1;
//  TMetaClass* ppropClass[2];
//  TStrings
  System::TObject* pCurObject;
  i = j = 0;
  nComponentCount = 0;
//берем все, что можно
 Typinfo::TTypeKinds SupportKinds;//,SupportKinds1,SupportKinds2;
         SupportKinds<< tkWString<<tkChar<<tkString<<tkUString; // << tkUnknown << tkInteger << tkChar << tkEnumeration <<
           //tkFloat <<  tkString << tkSet << tkClass << tkMethod << tkWChar << tkLString << tkWString << tkVariant << tkArray << tkRecord << tkInterface << tkInt64 << tkDynArray;
//         SupportKinds1<<  tkClass;// << tkMethod;//tkUnknown << tkInteger << tkChar << tkEnumeration <<
//         SupportKinds2<< tkWString  << tkUnknown << tkInteger << tkChar << tkEnumeration <<
//           tkFloat <<  tkString << tkSet << tkClass << tkMethod << tkWChar << tkLString << tkWString << tkVariant << tkArray << tkRecord << tkInterface << tkInt64 << tkDynArray;
  Typinfo::TPropList pListStrings;//[3],pListClass[3];

  if( ( !pCtrl ) || ( !pKeyStrList)|| ( !pValStrList ))
  {
    return ;
  }
//  fileClassNames = ExtractFilePath (Application->ExeName)+"TStringsNewTypes.txt";
//  if(FileExists(fileClassNames))
//    NewClassList->LoadFromFile(fileClassNames);
//  TCcount=NewClassList->Count;
  pCurObject = pCtrl;
  nStringsCount = GetPropList((Typinfo::PTypeInfo)(pCurObject->ClassInfo()),
                               SupportKinds,
                              ((Typinfo::PPropList)(&pListStrings)));
  for( i = 0; i < nStringsCount;  i ++ )
  {
    propValue=GetWideStrProp(pCurObject,pListStrings[i]);
    if(TranslateWord(pKeyStrList,pValStrList,(String*)&propValue)!=-1)
    {
       SetWideStrProp(pCurObject, pListStrings[i], propValue);
    }
  }
  TranslateStrings(pKeyStrList,pValStrList, pCurObject);
  nComponentCount = pCtrl->ComponentCount;
  for( i = 0; i < nComponentCount; i ++ )
  {
    pCurObject = pCtrl->Components[ i ];
    //получаем список строковых свойств
    nStringsCount = GetPropList((Typinfo::PTypeInfo)(pCurObject->ClassInfo()),
                                 SupportKinds,
                                ((Typinfo::PPropList)(&pListStrings)));
    for( j = 0; j < nStringsCount;  j ++ )
    {
      propValue = GetWideStrProp(pCurObject,pListStrings[j]);
      propValue = AdeptWord(propValue);
      if( pCtrl->Components[ i ]->ClassNameIs( L"TMenuItem" ) == true )
      {
        propValue = StripHotkey( propValue );// !!! "StripHotkey" удаляет из строки символ горячей клавиши (например, "&")
      }
      if(TranslateWord(pKeyStrList,pValStrList,(String*)&propValue)!=-1)
      {
        propValue = DeleteRN(propValue);
        SetWideStrProp(pCurObject, pListStrings[j], propValue);
      }
    }
    TranslateStrings(pKeyStrList,pValStrList, pCurObject);
  }
  propName = pCtrl->ClassName();
  if(propName == "TaPanel")
  propName="";
  if(dynamic_cast<TWinControl *>(pCtrl))
  {
    nControlCount = ((TWinControl *)pCtrl)->ControlCount;
    //propName = pCtrl->ClassName();
    for( i = 0; i < nControlCount; i ++ )
    {
     //  pCurObject = ((TWinControl *)pCtrl)->Controls[ i ];
      //получаем список строковых свойств
  //    nStringsCount = GetPropList((Typinfo::PTypeInfo)(pCurObject->ClassInfo()),
  //                                 SupportKinds,
  //                                ((Typinfo::PPropList)(&pListStrings)));
  //    for( j = 0; j < nStringsCount;  j ++ )
  //    {
  //      propValue=GetWideStrProp(pCurObject,pListStrings[j]);
  //      if(TranslateWord(pKeyStrList,pValStrList,(String*)&propValue)!=-1)
  //      {
  //         SetWideStrProp(pCurObject, pListStrings[j], propValue);
  //      }
  //    }
       //  TranslateStrings(pKeyStrList,pValStrList, pCurObject);
      //  for(k=0;k<((TWinControl*)pCurObject)->ControlCount;k++)
          TranslateControl( ((TWinControl *)pCtrl)->Controls[ i ], pKeyStrList,pValStrList );
    }
  }
}
//
//    //получаем список свойств-классов
//
//    nClassCount[0] = GetPropList((Typinfo::PTypeInfo)(pCurObject->ClassInfo()),
//                               SupportKinds1,
//                              ((Typinfo::PPropList)(&pListClass[0])));
//    ClassName=pCurObject->ClassName();
// #ifdef VTREE
//    VirtualSTreeTr(pKeyStrList,pValStrList,pCurObject);
//    if(ClassName=="TaTreeEdit")
//      if(dynamic_cast<TControl *>(pCurObject))
//        for(j=0;j<((TControl*)pCurObject)->ComponentCount;j++)
//           VirtualSTreeTr(pKeyStrList,pValStrList,(TObject*)(((TControl*)pCurObject)->Components[j]));
//#endif
//    if(ClassName=="TListView")
//      for(j=0;j<((TListView*)pCurObject)->Columns->Count;j++)
//      {   tWS=((TTntListView*)pCurObject)->Columns->Items[j]->Caption;
//          if(TranslateWord(pKeyStrList,pValStrList, (String*)&tWS)!=-1)
//            ((TTntListView*)pCurObject)->Columns->Items[j]->Caption=tWS;
//      }
//    if(ClassName=="TTntStringGrid")
//       for(j=0;j<((TTntStringGrid*)pCurObject)->ColCount;j++)
//          for(k=0;k<((TTntStringGrid*)pCurObject)->RowCount;k++)
//          { tWS=((TTntStringGrid*)pCurObject)->Cells[j][k];
//            if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
//              ((TTntStringGrid*)pCurObject)->Cells[j][k]=tWS;
//          }
//    //1-я вложенность-----------------------------
//    for( j = 0; j < nClassCount[0];  j++)  //цикл по объектам компонента
//    {  propClassName = pListClass[0][j]->Name;
//      ppropClass[0]=GetObjectPropClass(pCurObject,pListClass[0][j]); //берем объект
//      if( ppropClass[0]->ClassNameIs("TTntStrings"))
//      {
//           Tsl=NULL;
//           SavedItemIndex=-2;
//           if(ClassName=="TTntRichEdit")
//           { if(propClassName=="Lines")
//             Tsl=((TTntRichEdit*)pCurObject)->Lines;
//           }else
//           if(ClassName=="TTntComboBox")
//           { if(propClassName=="Items")
//             Tsl=((TTntComboBox*)pCurObject)->Items;
//             SavedItemIndex=((TTntComboBox*)pCurObject)->ItemIndex;
//           }else
//           if(ClassName=="TTntCheckListBox")
//           { if(propClassName=="Items")
//             Tsl=((TTntCheckListBox*)pCurObject)->Items;
//             SavedItemIndex=((TTntCheckListBox*)pCurObject)->ItemIndex;
//           }else
//           if(ClassName=="TTntRadioGroup")
//           {  if(propClassName=="Items")
//              Tsl=((TTntRadioGroup*)pCurObject)->Items;
//              SavedItemIndex=((TTntRadioGroup*)pCurObject)->ItemIndex;
//           }else
////           if(ClassName=="TTntMemo")
////           {  if(propClassName=="Lines")
////              Tsl=((TTntMemo*)pCurObject)->Lines;
////           }else
//           NewClassList->Add(ClassName);
////           if(ClassName=="TTntStringGrid")
////           {  if(propClassName=="Rows")
////              Tsl=((TTntStringGrid*)pCurObject)->Rows;
////           }
//           if(Tsl)
//           for(k=0;k<Tsl->Count;k++)
//           { tWS = Tsl->Strings[k];
//             if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
//                Tsl->Strings[k]= tWS;
//           }
//          if(SavedItemIndex!=-2)
//          if(ClassName=="TTntComboBox")
//          ((TTntComboBox*)pCurObject)->ItemIndex= SavedItemIndex;
//          if(ClassName=="TTntCheckListBox")
//          ((TTntCheckListBox*)pCurObject)->ItemIndex =SavedItemIndex;
//          if(ClassName=="TTntRadioGroup")
//          ((TTntRadioGroup*)pCurObject)->ItemIndex =SavedItemIndex;
//      }
//    }
//  }
//  if(NewClassList->Count>TntCcount)
//    NewClassList->SaveToFile(fileClassNames);
//  delete NewClassList;
//  if( pForm->Menu != NULL )
//  {
//    pForm->Menu->AutoHotkeys = MnItmAutoFlag;
//  }
 //  return 0xFF;


//}
//******************************************************************************
int TTranslator::PutComponentsInfo( TForm *pForm, TDictItem *pKeyStrList,TDictItem *pValStrList )
{
  int i = 0, j = 0,k,SavedItemIndex;
  int Ccount;
  AnsiString  propClassName,propTypeName,ClassName,fileClassNames;
  String propValue,tWS;
  TStrings* Tsl;
  TStringList *NewClassList=NULL;
  NewClassList=new  TStringList;
  NewClassList->Clear();
  NewClassList->Sorted=true;
  NewClassList->Duplicates=System::Types::dupIgnore;
  int nStringsCount[3], nClassCount[3], nComponentCount = 0;
  TMenuItemAutoFlag MnItmAutoFlag = maManual;
//  int nPropCount,nPropCount1;
  TMetaClass* ppropClass[2];
//  TTntStrings
  System::TObject* pCurObject;
  i = j =  0;
  nComponentCount = 0;
//берем все, что можно
 Typinfo::TTypeKinds SupportKinds,SupportKinds1,SupportKinds2;
         SupportKinds<< tkWString ; // << tkUnknown << tkInteger << tkChar << tkEnumeration <<
           //tkFloat <<  tkString << tkSet << tkClass << tkMethod << tkWChar << tkLString << tkWString << tkVariant << tkArray << tkRecord << tkInterface << tkInt64 << tkDynArray;
         SupportKinds1<<  tkClass;// << tkMethod;//tkUnknown << tkInteger << tkChar << tkEnumeration <<
         SupportKinds2<< tkWString  << tkUnknown << tkInteger << tkChar << tkEnumeration <<
           tkFloat <<  tkString << tkSet << tkClass << tkMethod << tkWChar << tkLString << tkWString << tkVariant << tkArray << tkRecord << tkInterface << tkInt64 << tkDynArray;
  Typinfo::TPropList pListStrings[3],pListClass[3];

  if( ( !pForm ) || ( !pKeyStrList)|| ( !pValStrList ))
  {
    return 0;
  }
  fileClassNames = ExtractFilePath (Application->ExeName)+"TStringsNewTypes.txt";
  if(FileExists(fileClassNames))
    NewClassList->LoadFromFile(fileClassNames);
  Ccount=NewClassList->Count;

  if( pForm->Menu != NULL )
  {
    MnItmAutoFlag = pForm->Menu->AutoHotkeys;
    pForm->Menu->AutoHotkeys = maManual;
  }
  if((pKeyStrList -> IndexOf(  pForm->Caption  ))!=-1)
  if( pValStrList->Strings[ pKeyStrList -> IndexOf(  pForm->Caption  ) ] != L"" )
  {
    pForm->Caption = pValStrList->Strings[ pKeyStrList -> IndexOf(  pForm->Caption ) ];
  }
  if( pKeyStrList -> IndexOf(  pForm->Hint )!=-1)
  if( pValStrList->Strings[ pKeyStrList -> IndexOf(  pForm->Hint ) ] != L"" )
  {
    pForm->Hint = pValStrList->Strings[ pKeyStrList -> IndexOf(  pForm->Hint ) ];
  }

  nComponentCount = pForm->ComponentCount;

  for( i = 0; i < nComponentCount; i ++ )
  {  //получаем список строковых свойств
    nStringsCount[0] = GetPropList((Typinfo::PTypeInfo)(pForm->Components[ i ]->ClassInfo()),
                                 SupportKinds,
                                ((Typinfo::PPropList)(&pListStrings[0])));
    for( j = 0; j < nStringsCount[0];  j++)
    {
      propValue=GetWideStrProp(pForm->Components[ i ],pListStrings[0][j]);
      if(TranslateWord(pKeyStrList,pValStrList,(String*)&propValue)!=-1)
      {
         SetWideStrProp(pForm->Components[ i ], pListStrings[0][j], propValue);
      }
    }
    //получаем список свойств-классов
    nClassCount[0] = GetPropList((Typinfo::PTypeInfo)(pForm->Components[ i ]->ClassInfo()),
                               SupportKinds1,
                              ((Typinfo::PPropList)(&pListClass[0])));
    pCurObject= pForm->Components[ i ] ;
    ClassName=pCurObject->ClassName();
 #ifdef VTREE
    VirtualSTreeTr(pKeyStrList,pValStrList,pCurObject);
    if(ClassName=="TaTreeEdit")
    {
      if(dynamic_cast<TControl *>(pCurObject))
      {
        for(j=0;j<((TControl*)pCurObject)->ComponentCount;j++)
        {
          VirtualSTreeTr(pKeyStrList,pValStrList,(TObject*)(((TControl*)pCurObject)->Components[j]));
        }
      }
    }
    else
#endif
      if(ClassName=="TListView")
      {
        for(j=0;j<((TListView*)pCurObject)->Columns->Count;j++)
        {
          tWS=((TListView*)pCurObject)->Columns->Items[j]->Caption;
          if(TranslateWord(pKeyStrList,pValStrList, (String*)&tWS)!=-1)
          {
            ((TListView*)pCurObject)->Columns->Items[j]->Caption=tWS;
          }
        }
      }
    else
      if(ClassName=="TStringGrid")
      {
        for(j=0;j<((TStringGrid*)pCurObject)->ColCount;j++)
        {
          for(k=0;k<((TStringGrid*)pCurObject)->RowCount;k++)
          {
            tWS=((TStringGrid*)pCurObject)->Cells[j][k];
            if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
            {
              ((TStringGrid*)pCurObject)->Cells[j][k]=tWS;
            }
          }
        }
      }
    else
      if( ClassName == "TTreeView" )
      {
        for( j = 0; j < ((TTreeView *)pCurObject)->Items->Count; j ++ )
        {
          tWS = ((TTreeView *)pCurObject)->Items->Item[ j ]->Text;
          if( TranslateWord( pKeyStrList, pValStrList, (String *)&tWS ) !=-1 )
          {
            ((TTreeView *)pCurObject)->Items->Item[ j ]->Text = tWS;
          }
        }
      }
    //1-я вложенность-----------------------------
    for( j = 0; j < nClassCount[0];  j ++ )//цикл по объектам компонента
    {
      propClassName = pListClass[0][j]->Name;
      ppropClass[0] = GetObjectPropClass(pCurObject,pListClass[0][j]);//берем объект
      if( ppropClass[0]->ClassNameIs("TStrings") )
      {
        Tsl=NULL;
        SavedItemIndex=-2;
        if(ClassName=="TRichEdit")
        {
          if(propClassName=="Lines")
          {
            Tsl=((TRichEdit*)pCurObject)->Lines;
          }
        }
        else
          if((ClassName=="TComboBox") || (ClassName=="TMComboBox"))
          {
            if(propClassName=="Items")
            {
              Tsl=((TComboBox*)pCurObject)->Items;
            }
            SavedItemIndex=((TComboBox*)pCurObject)->ItemIndex;
          }
        else
          if(ClassName=="TCheckListBox")
          {
            if(propClassName=="Items")
            {
              Tsl=((TCheckListBox*)pCurObject)->Items;
            }
            SavedItemIndex=((TCheckListBox*)pCurObject)->ItemIndex;
          }
        else
          if(ClassName=="TRadioGroup")
          {
            if(propClassName=="Items")
            {
              Tsl=((TRadioGroup*)pCurObject)->Items;
            }
            SavedItemIndex=((TRadioGroup*)pCurObject)->ItemIndex;
          }
        else
//          if(ClassName=="TMemo")
//          {
//            if(propClassName=="Lines")
//            {
//              Tsl=((TMemo*)pCurObject)->Lines;
//            }
//          }
//        else
            NewClassList->Add(ClassName);
//           if(ClassName=="TStringGrid")
//           {  if(propClassName=="Rows")
//              Tsl=((TStringGrid*)pCurObject)->Rows;
//           }
           if(Tsl)
           for(k=0;k<Tsl->Count;k++)
           { tWS = Tsl->Strings[k];
             if(TranslateWord(pKeyStrList,pValStrList,(String*)&tWS)!=-1)
                Tsl->Strings[k]= tWS;
           }
          if(SavedItemIndex!=-2)
          if((ClassName=="TComboBox") || (ClassName=="TMComboBox"))
          ((TComboBox*)pCurObject)->ItemIndex= SavedItemIndex;
          if(ClassName=="TCheckListBox")
          ((TCheckListBox*)pCurObject)->ItemIndex =SavedItemIndex;
          if(ClassName=="TRadioGroup")
          ((TRadioGroup*)pCurObject)->ItemIndex =SavedItemIndex;
      }
    }
  }
  if(NewClassList->Count>Ccount)
    NewClassList->SaveToFile(fileClassNames);
  delete NewClassList;
  if( pForm->Menu != NULL )
  {
    pForm->Menu->AutoHotkeys = MnItmAutoFlag;
  }
  return 0xFF;
}
//----------------------
void TTranslator::AdeptToUnicode()
{
  int i,j,pos;
  TStringList *adeptList;
  String WSt,WStVal;
  if(AdeptToUn)return;
  adeptList = new TStringList;
  adeptList->Sorted=false; adeptList->CaseSensitive=false; adeptList->Duplicates=System::Types::dupAccept;
  for(i=NUM_SLUJ_SECT;i<pslSections->Count;i++)
  { adeptList->Clear();
    DictFile->ReadSectionValues(pslSections->Strings[i],adeptList);
    DictFile->EraseSection(pslSections->Strings[i]);
    for(j=0;j<adeptList->Count;j++)
    {
      { pos = adeptList->Strings[j].Pos(L"=");
        WSt = adeptList->Strings[j].SubString(0,pos-1);
        WStVal = adeptList->Strings[j].SubString(pos+1,adeptList->Strings[j].Length()+1);
        WSt.Insert(RAZD,1);WStVal.Insert(RAZD,1);
        WSt.Insert(RAZD,WSt.Length()+1);WStVal.Insert(RAZD,WStVal.Length()+1);
      }
      DictFile->WriteString(pslSections->Strings[i],WSt,WStVal);
    }
  }
  DictFile->WriteBool(SETTINGS,ADEPT_CONST,1);
  DictFile->UpdateFile();
}
//--------------------

// #undef _UNICODE

