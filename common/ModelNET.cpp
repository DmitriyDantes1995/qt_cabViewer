/******************************************************************************|
| Project  : Aircraft training simulator                                       |
| Software : Equipment models service RaNET                                    |
| File Name: ModelNET.cpp                                                      |
| Copyright (c) Russian Avionics, 2006-10                                      |
| Last change 05.05.2010                                                       |
| ALL RIGHTS RESERVED                                                          |
|******************************************************************************|
| UDP socket for data exchange between services and models                     |
|******************************************************************************/

#include <SyncObjs.hpp>
#include "ModelNET.h"
#pragma pack(push, 1)

CRITICAL_SECTION 		   ICMPCritSect;
unsigned long WINAPI proc( void far *lpParam ){Cdgnet *p = ( Cdgnet* ) lpParam;if( p ){p->Exec();p->th_flag=true; }return 1;}
unsigned long WINAPI procICMP( void far *lpParam ){CPing *p = ( CPing* )lpParam;if( p )p->Exec(); return 1;}
CRITICAL_SECTION Cdgnet::UDPCritSect;int Cdgnet::FObjectCnt = 0;

Cdgnet::Cdgnet(void *AOwner, unsigned char typeproto,unsigned int port ,FDgcallback f ,DWORD  ip){
 FOwner=AOwner;if( !FObjectCnt )InitializeCriticalSection( &UDPCritSect );
 m_hSocket = NULL;m_Port = 0;th_flag = false;FD_ZERO(&ReadSocket);
 m_hThread = NULL;userfunc = NULL;userfuncX = NULL;IPaddr = ip;
 m_TypeProto = IPPROTO_UDP;m_AddrFamily = AF_INET;m_TypeSock = SOCK_DGRAM;
 FProto = typeproto;	SetPort(port);	SetCallBack(f);	Create();	FObjectCnt++;
}
Cdgnet::Cdgnet(void *AOwner, unsigned char typeproto,unsigned int port ,FDgXcallback f ,DWORD  ip, void *userdata){
 FOwner=AOwner;if( !FObjectCnt )InitializeCriticalSection( &UDPCritSect );
 m_hSocket = NULL;m_Port = 0;th_flag = false;FD_ZERO(&ReadSocket);m_hThread = NULL;
 userfunc = NULL;userfuncX = NULL;IPaddr = ip;
 m_TypeProto = IPPROTO_UDP;m_AddrFamily = AF_INET;m_TypeSock = SOCK_DGRAM;
 FProto = typeproto;	SetPort(port);SetCallBack(f); pUserData = userdata;Create();FObjectCnt++;
}
Cdgnet::~Cdgnet(){FObjectCnt--;Destroy();if( !FObjectCnt ){DeleteCriticalSection(&UDPCritSect);	WSACleanup();}}
bool Cdgnet::Create(){sockaddr_in psa;if( m_hSocket )return true;
 if( !readbuf.buf ){ readbuf.buf = (char *)malloc(SIZE_BUFFER_DEFAULT);
  if( !readbuf.buf )return false; readbuf.size = SIZE_BUFFER_DEFAULT; readbuf.offset = 0;
 }
 if( !sendbuf.buf ) { sendbuf.buf = (char *)malloc(SIZE_BUFFER_DEFAULT);
  if( !sendbuf.buf )return false; sendbuf.size = SIZE_BUFFER_DEFAULT; sendbuf.offset = 0;
 }
 WSAData data;if(WSAStartup(MAKEWORD(2,2),&data)){WSACleanup();return false;}
 m_hSocket = socket(m_AddrFamily,m_TypeSock,m_TypeProto);
 if( m_hSocket == SOCKET_ERROR )return false;
 if( FProto&TYPE_PROTO_BROADCAST ){
   char bBroadcast = true;
   if(setsockopt(m_hSocket,SOL_SOCKET,SO_BROADCAST,&bBroadcast,sizeof(bBroadcast))==SOCKET_ERROR){
	 closesocket(m_hSocket); m_hSocket = 0; return false;
	}
 }
//делаю размер пакетов на прием и передачу максимально возможными
 int SizeRcvSndBuf = 1024*64;unsigned int MaxMsgSize = 0;int sMaxMsgSize = sizeof(MaxMsgSize);
 if(getsockopt(m_hSocket,SOL_SOCKET,SO_MAX_MSG_SIZE,(char *)&MaxMsgSize,&sMaxMsgSize)!=SOCKET_ERROR) SizeRcvSndBuf = MaxMsgSize;
 setsockopt(m_hSocket,SOL_SOCKET,SO_RCVBUF,(char *)&SizeRcvSndBuf,sizeof(SizeRcvSndBuf));
 setsockopt(m_hSocket,SOL_SOCKET,SO_SNDBUF,(char *)&SizeRcvSndBuf,sizeof(SizeRcvSndBuf));

 if( userfunc || userfuncX ){
l_bind :
  psa.sin_family 		= AF_INET;
  psa.sin_addr.s_addr = IPaddr;
  psa.sin_port 		= htons(m_Port);
  if( bind(m_hSocket,(sockaddr*)&psa,sizeof(psa)) == SOCKET_ERROR )
  {int err = WSAGetLastError();
   switch( err ){
   case WSAEADDRINUSE :
        bool bReuseaddr = true;
        setsockopt(m_hSocket,SOL_SOCKET,SO_REUSEADDR,(char *)&bReuseaddr,sizeof(bReuseaddr));
      if (DebugHook==1) {
        char msg[200];sprintf(msg,"Bind Error: reconnection to opened port #%d",m_Port);
        MessageBoxA(NULL , msg, "ModelNet", MB_OK | MB_ICONERROR );
      }
        goto l_bind;
    	break;
    }
   closesocket(m_hSocket); m_hSocket = 0; return false;
  }
  FD_SET(m_hSocket,&ReadSocket);
  if( m_hThread == NULL ){th_flag = true;
   m_hThread = ( HANDLE )CreateThread(NULL,0,&proc,this,0,&dwThreadId);
  }
 }//if( userfunc || userfuncX )
 return true;
}
void Cdgnet::Destroy(){th_flag=false;unsigned long ExitCode=0;int res=SOCKET_ERROR;
 psa_send.sin_family=m_AddrFamily;psa_send.sin_port=htons( m_Port );
 psa_send.sin_addr.s_addr = inet_addr("127.0.0.1");
//Разблокировка select в ф-ции Exec()
 res=sendto(m_hSocket,(char *)&ExitCode, sizeof(ExitCode),0,(sockaddr*)&psa_send, sizeof(sockaddr_in));
 if(res==SOCKET_ERROR){
   if(m_hThread)TerminateThread(m_hThread,ExitCode);}
 else {
  if(m_hThread){
   int cFlag=0;
   while(!th_flag){ cFlag++; } th_flag=false;
   CloseHandle(m_hThread);
  }
 }
 m_hThread = NULL;
 if(m_hSocket)closesocket(m_hSocket);m_hSocket=0;userfunc = NULL;userfuncX = NULL;
 readbuf.destroy(); sendbuf.destroy();FD_ZERO(&ReadSocket);
}
bool Cdgnet::Exec(){ unsigned long nBytesQueue=0;int rv;
 psa_recv.sin_family 		= m_AddrFamily;
 psa_recv.sin_addr.s_addr 	= htonl( INADDR_ANY );
 psa_recv.sin_port		 	= htons( m_Port );
 int nFromSize 			 	= sizeof(sockaddr_in);
 FD_ZERO(&ReadSocket);FD_SET(m_hSocket,&ReadSocket);
  while(th_flag){
   select(0,&ReadSocket,NULL,NULL,NULL);
   rv = ioctlsocket(m_hSocket,FIONREAD,&nBytesQueue);
   if( (readbuf.size < nBytesQueue) && (rv!=SOCKET_ERROR)){
	readbuf.buf = (char *)realloc( readbuf.buf, nBytesQueue );
	if(!readbuf.buf){delete this; return false;}
	readbuf.size = nBytesQueue;
   }
   rv = recvfrom( m_hSocket, readbuf.buf, readbuf.size, 0, (sockaddr*)&psa_recv, &nFromSize);
   if( rv!=SOCKET_ERROR ){
	EnterCriticalSection(&UDPCritSect);
	try {  from_ip = psa_recv.sin_addr.S_un.S_addr;
			if(userfunc)userfunc(FOwner,(void *)readbuf.buf,rv);
			if(userfuncX)userfuncX(FOwner,(void *)readbuf.buf,rv,pUserData);
		 }
	__finally {LeaveCriticalSection(&UDPCritSect);}
   }
  };//while
 return true;
}
int Cdgnet::Send(char *buf,int size){
 return sendto(m_hSocket, buf, size, 0, (sockaddr*)&psa_send, sizeof(sockaddr_in));
}
int Cdgnet::Sendto( char far *sIP, unsigned long port, char *buf, int size ){
 if(!sIP)return 0;
 return Sendto( inet_addr(sIP), port, buf, size );
}
int Cdgnet::Sendto( DWORD IP, unsigned long port, char *buf, int size ){
 psa_send.sin_family 	  = m_AddrFamily;
 psa_send.sin_addr.s_addr = IP;
 psa_send.sin_port 		  = htons(port);
 return Send( buf, size );
}
int Cdgnet::Sendall( unsigned long port, char *buf, int size ){
 psa_send.sin_family 	  = m_AddrFamily;
 psa_send.sin_addr.s_addr = htonl(INADDR_BROADCAST);
 psa_send.sin_port 		  = htons(port);
 return Send( buf, size );
}
int Cdgnet::SendallSubnet( unsigned long port, char *buf, int size ){
 psa_send.sin_family 	  = m_AddrFamily;
 psa_send.sin_addr.s_addr = IPaddr;
 psa_send.sin_addr.s_impno= 0xff;
 psa_send.sin_port 		  = htons(port);
 return Send( buf, size );
}
bool Cdgnet::CheckCompatibleSubNet(DWORD ip, DWORD mask){
 if( (IPaddr&mask) == (ip&mask))return true;
 return false;
}
//------------------------------------------------------
//-------------------- class CPing ---------------------
//------------------------------------------------------
CPing::CPing( void *AOwner, FPingCallback f, HANDLE h ){FOwner=AOwner;
 FTimeout = 1000;	m_hThread = 0; m_hPing = h;	SetCallBack(f);
}
CPing::~CPing(){Destroy();}
void CPing::Destroy(){DWORD ExitCode=0;userfunc = NULL;
 if( m_hThread ) TerminateThread(m_hThread,ExitCode); m_hThread = NULL;
}
bool CPing::Ping( DWORD IP, DWORD Timeout ){
 if( m_hPing == INVALID_HANDLE_VALUE )return false;
 if( m_hThread == NULL ) {IPaddr = IP; FTimeout = Timeout;
  m_hThread = ( HANDLE )CreateThread(NULL,0,&procICMP,this,0,&dwThreadId);return true;
 }return false;
}
void CPing::Exec(){
 while(1){
  DWORD state = IcmpSendEcho( m_hPing, IPaddr, NULL, 0,
  NULL, (LPVOID)FReplyBuffer, sizeof(FReplyBuffer), FTimeout );
  EnterCriticalSection(&ICMPCritSect);
	try
	 {
	  if(userfunc)
	  {
	   if(state)userfunc( FOwner, FReplyBuffer[0].Address, FReplyBuffer[0].Status == IP_SUCCESS );
	   else userfunc( FOwner, IPaddr, false );
	  }
	 }
	__finally {LeaveCriticalSection(&ICMPCritSect);}
//  if( FReplyBuffer[0].Status == IP_SUCCESS )
  Sleep( FTimeout );
 }
}

//------------------------------------------------------
//-------------------- class CICMP ---------------------
//------------------------------------------------------
int CICMP::FObjectCnt = 0;
CICMP::CICMP(){FPingCount = 0; m_hICMP = 0;
 if( !FObjectCnt )InitializeCriticalSection( &ICMPCritSect );
 FObjectCnt++;
}
CICMP::~CICMP(){Destroy();}
void CICMP::Destroy(){
 for( int i=0;i<FPingCount;i++ ) if( pPing[i] )delete pPing[i];
 if( m_hICMP )IcmpCloseHandle( m_hICMP );
 FObjectCnt--;
 if( !FObjectCnt )DeleteCriticalSection(&ICMPCritSect);
}
bool CICMP::Ping(  void *AOwner, FPingCallback f, LPVOID IP, DWORD Size, DWORD Timeout ){
 if( (m_hICMP = IcmpCreateFile()) == INVALID_HANDLE_VALUE )return false;
 for( int i=0;i<Size/(sizeof(DWORD));i++ ){
  CPing *p = new CPing( AOwner, f, m_hICMP );
  pPing[FPingCount] = p; FPingCount++;
  p->Ping( ((DWORD *)IP)[i], Timeout );
 }
 return true;
}
bool CICMP::Ping(  void *AOwner, FPingCallback f, DWORD IP, DWORD Timeout ){
 return Ping(  AOwner,  f, (LPVOID)&IP, sizeof(DWORD), Timeout );
}
bool CICMP::Ping(  void *AOwner, FPingCallback f, char far *sIP, DWORD Timeout ){
 DWORD IP = inet_addr( sIP );
 return Ping(  AOwner,  f, (LPVOID)&IP, sizeof(DWORD), Timeout );
}

#pragma pack(pop)


