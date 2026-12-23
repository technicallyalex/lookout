// SPDX-License-Identifier: GPL-2.0-or-later
#include "setup-window.hpp"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <tlhelp32.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstdio>

namespace fs=std::filesystem;
namespace {
bool extract(HINSTANCE instance,int id,const fs::path &file){
 const auto resource=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);
 if(!resource)return false;
 const auto block=LoadResource(instance,resource);
 const auto data=static_cast<const char*>(LockResource(block));
 if(!data)return false;
 std::ofstream out(file,std::ios::binary);
 out.write(data,SizeofResource(instance,resource));
 return bool(out);
}

std::string readFile(const fs::path &file){
 std::ifstream stream(file,std::ios::binary);
 return {std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
}

std::wstring readResult(const fs::path &file){
 auto bytes=readFile(file);
 if(bytes.rfind("\xef\xbb\xbf",0)==0)bytes.erase(0,3);
 const auto end=bytes.find_last_not_of("\r\n");
 bytes.resize(end==std::string::npos?0:end+1);
 if(bytes.empty() || bytes.size()>8192)return L"Close OBS Studio and run setup again.";
 const int size=static_cast<int>(bytes.size());
 const int length=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),size,nullptr,0);
 if(!length)return L"Setup could not read its result. Run it again with OBS closed.";
 std::wstring result(length,L'\0');
 MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),size,result.data(),length);
 return result;
}

bool obsRunning(){
 const HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 if(snapshot==INVALID_HANDLE_VALUE)return false;
 PROCESSENTRY32W entry{sizeof(entry)};
 bool active=false;
 for(bool found=Process32FirstW(snapshot,&entry)!=FALSE;found;found=Process32NextW(snapshot,&entry)!=FALSE){
  if(_wcsicmp(entry.szExeFile,L"obs64.exe")==0){active=true;break;}
 }
 CloseHandle(snapshot);
 return active;
}

bool installed(){
 wchar_t value[32768]{};
 const auto length=GetEnvironmentVariableW(L"ProgramData",value,static_cast<DWORD>(std::size(value)));
 if(!length || length>=std::size(value))return false;
 std::error_code error;
 const auto root=fs::path(value)/L"obs-studio"/L"plugins";
 return fs::is_regular_file(root/L"lookout"/L"lookout.dll",error) ||
        fs::is_regular_file(root/L"obs-sentinel"/L"obs-sentinel.dll",error);
}

bool waitForObs(SetupWindow &setup,DWORD pid,std::wstring &status,const std::wstring &restartEvent,fs::path &restartPath){
 HANDLE process=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!process){
  if(GetLastError()==ERROR_INVALID_PARAMETER)return true;
  status=L"Setup could not wait for OBS Studio to close. Close OBS and run setup again.";
  return false;
 }
 wchar_t path[32768]{};
 DWORD length=static_cast<DWORD>(std::size(path));
 const bool isObs=QueryFullProcessImageNameW(process,0,path,&length) &&
  _wcsicmp(fs::path(path).filename().c_str(),L"obs64.exe")==0;
 if(!isObs){
  CloseHandle(process);
  status=L"Setup could not identify the OBS process. Close OBS and run setup again.";
  return false;
 }
 if(!restartEvent.empty()){
  HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,restartEvent.c_str());
  if(ready){
   if(SetEvent(ready))restartPath=path;
   CloseHandle(ready);
  }
 }
 if(WaitForSingleObject(process,0)!=WAIT_OBJECT_0)setup.waiting(!restartPath.empty());
 const DWORD result=setup.wait(process);
 CloseHandle(process);
 if(result==WAIT_OBJECT_0)return true;
 status=L"Setup could not confirm that OBS Studio closed. Run setup again.";
 return false;
}

int runInstaller(HINSTANCE instance,SetupWindow &setup,bool verify,std::wstring &status){
 int result=1;
 status=L"Setup could not prepare the lookout files.";
 std::error_code error;
 const auto parent=fs::canonical(fs::temp_directory_path());
 GUID guid{};
 wchar_t token[40]{};
 if(FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid,token,40))return result;
 const auto folder=parent/(std::wstring(L"lookout-setup-")+token);
 if(!fs::create_directory(folder))return result;
 try{
  setup.progress(1,L"Preparing the installation package");
  if(extract(instance,101,folder/L"payload.zip") && extract(instance,102,folder/L"install.ps1")){
   wchar_t windows[MAX_PATH]{};
   GetSystemDirectoryW(windows,MAX_PATH);
   const auto powershell=fs::path(windows)/L"WindowsPowerShell/v1.0/powershell.exe";
   std::wstring command=L"\""+powershell.wstring()+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+
    (folder/L"install.ps1").wstring()+L"\""+(verify?L" -VerifyOnly":L"");
   STARTUPINFOW startup{};
   startup.cb=sizeof(startup);
   PROCESS_INFORMATION process{};
   if(CreateProcessW(powershell.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&startup,&process)){
    std::string previousStage;
    setup.wait(process.hProcess,[&]{
     const auto stage=readFile(folder/L"stage.txt");
     if(stage==previousStage)return;
     previousStage=stage;
     if(stage.rfind("checking",0)==0)setup.progress(1,L"Checking installation files");
     if(stage.rfind("copying",0)==0)setup.progress(2,L"Copying and checking plugin files");
     if(stage.rfind("applying",0)==0)setup.progress(3,L"Installing the plugin");
    });
    DWORD code=1;
    GetExitCodeProcess(process.hProcess,&code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    result=static_cast<int>(code);
    status=readResult(folder/L"result.txt");
   }
  }
 }catch(const std::exception &){status=L"Setup could not prepare the lookout files.";}
 if(fs::weakly_canonical(folder,error).parent_path()==parent && !error &&
    folder.filename().wstring().rfind(L"lookout-setup-",0)==0)fs::remove_all(folder,error);
 return result;
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
 bool verify=false,silent=false,elevated=false,queued=false,portable=false,parentRestarts=false,valid=true;
 DWORD obsPid=0;
 std::wstring restartEvent;
 fs::path restartPath,previewDirectory;
 int argc=0;
 auto **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
 if(!argv)return 1;
 for(int i=1;i<argc;++i){
  const std::wstring arg=argv[i];
  if(arg==L"--wait-for-obs"){
   queued=true;
   if(i+1>=argc){valid=false;break;}
   wchar_t *end=nullptr;
   const auto pid=wcstoul(argv[++i],&end,10);
   if(!pid || !end || *end || argv[i][0]==L'-'){valid=false;break;}
   obsPid=DWORD(pid);
  }else if(arg==L"--restart-event"){
   if(i+1>=argc){valid=false;break;}
   restartEvent=argv[++i];
   const std::wstring prefix=L"Local\\lookout-restart-";
   if(restartEvent.rfind(prefix,0)!=0 || restartEvent.size()!=prefix.size()+36 ||
      restartEvent.find_first_not_of(L"0123456789abcdef-",prefix.size())!=std::wstring::npos){
    valid=false;
    break;
   }
  }else if(arg==L"--preview-dir"){
   if(i+1>=argc){valid=false;break;}
   previewDirectory=argv[++i];
   if(previewDirectory.empty() || previewDirectory.native().rfind(L"--",0)==0){valid=false;break;}
  }else if(arg==L"--verify")verify=true;
  else if(arg==L"--silent")silent=true;
  else if(arg==L"--elevated")elevated=true;
  else if(arg==L"--restart-portable")portable=true;
  else if(arg==L"--parent-restarts")parentRestarts=true;
  else {valid=false;break;}
 }
 LocalFree(argv);
 if(!valid || (!restartEvent.empty() && !queued) || (portable && restartEvent.empty()))return 1;
 silent|=verify;
 SetupWindow setup(instance,!silent && previewDirectory.empty());
 if(!previewDirectory.empty())return setup.savePreviews(previewDirectory)?0:1;

 std::wstring status;
 if(queued && !waitForObs(setup,obsPid,status,verify?L"":restartEvent,restartPath)){
  setup.finish(false,status);
  if(silent)std::fwprintf(stderr,L"%ls\n",status.c_str());
  return 1;
 }
 if(!silent && !queued && !elevated && !setup.confirm(installed(),obsRunning))return 0;

 int result=1;
 try{result=runInstaller(instance,setup,verify,status);}
 catch(const std::exception &){status=L"Setup could not prepare the lookout files.";}

 if(result==5 && !verify && !elevated){
  setup.progress(2,L"Waiting for administrator approval");
  wchar_t self[32768]{};
  GetModuleFileNameW(nullptr,self,static_cast<DWORD>(std::size(self)));
  std::wstring args=L"--elevated --silent";
  if(!restartPath.empty())args+=L" --parent-restarts";
  SHELLEXECUTEINFOW run{};
  run.cbSize=sizeof(run);
  run.fMask=SEE_MASK_NOCLOSEPROCESS;
  run.lpVerb=L"runas";
  run.lpFile=self;
  run.lpParameters=args.c_str();
  run.nShow=SW_HIDE;
  if(ShellExecuteExW(&run) && run.hProcess){
   setup.progress(3,L"Administrator setup is applying the plugin");
   setup.wait(run.hProcess);
   DWORD code=1;
   GetExitCodeProcess(run.hProcess,&code);
   CloseHandle(run.hProcess);
   result=static_cast<int>(code);
   status=result?L"Administrator setup could not finish. Close OBS Studio and run setup as administrator to see the error.":
    L"Open OBS Studio and choose Docks → lookout. Your settings are preserved.";
  } else if(GetLastError()==ERROR_CANCELLED){
   status=L"Administrator approval was canceled. Run setup again when you’re ready to install.";
  } else {
   status=L"Setup could not start with administrator permissions. Run it as administrator with OBS Studio closed.";
  }
 }

 if(!result && !restartPath.empty()){
  const auto directory=restartPath.parent_path();
  std::wstring commandLine=L"\""+restartPath.wstring()+L"\"";
  if(portable)commandLine+=L" --portable";
  STARTUPINFOW startup{};
  startup.cb=sizeof(startup);
  PROCESS_INFORMATION process{};
  if(CreateProcessW(restartPath.c_str(),commandLine.data(),nullptr,nullptr,FALSE,0,nullptr,
                    directory.c_str(),&startup,&process)){
   CloseHandle(process.hThread);
   CloseHandle(process.hProcess);
   return 0;
  }
  status=L"lookout installed. Open OBS Studio manually to finish the restart.";
  result=1;
 }
 if(!result && parentRestarts)return 0;
 if(!result && !silent)status=L"Open OBS Studio and choose Docks → lookout. Your settings are preserved.";
 if(silent)std::fwprintf(stderr,L"%ls\n",status.c_str());
 else setup.finish(result==0,status);
 return result;
}
