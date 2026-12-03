// SPDX-License-Identifier: GPL-2.0-or-later
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstdio>
namespace fs=std::filesystem;
namespace {
class SetupProgress {
public:
 explicit SetupProgress(bool visible){
  if(!visible)return;
  initialized_=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
  if(!initialized_)return;
  if(FAILED(CoCreateInstance(CLSID_ProgressDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog_))))return;
  dialog_->SetTitle(L"lookout setup");
  started_=SUCCEEDED(dialog_->StartProgressDialog(nullptr,nullptr,
      PROGDLG_MARQUEEPROGRESS|PROGDLG_NOTIME|PROGDLG_NOCANCEL,nullptr));
  line(L"Preparing lookout files\u2026");
 }
 ~SetupProgress(){
  if(dialog_){
   if(started_)dialog_->StopProgressDialog();
   dialog_->Release();
  }
  if(initialized_)CoUninitialize();
 }
 void line(const wchar_t *text){
  if(started_)dialog_->SetLine(1,text,FALSE,nullptr);
 }
 SetupProgress(const SetupProgress &)=delete;
 SetupProgress &operator=(const SetupProgress &)=delete;
private:
 IProgressDialog *dialog_=nullptr;
 bool initialized_=false,started_=false;
};

bool extract(HINSTANCE instance,int id,const fs::path &file){
 const auto resource=FindResourceW(instance,MAKEINTRESOURCEW(id),RT_RCDATA);if(!resource)return false;
 const auto block=LoadResource(instance,resource);const auto data=static_cast<const char*>(LockResource(block));if(!data)return false;
 std::ofstream out(file,std::ios::binary);out.write(data,SizeofResource(instance,resource));return bool(out);
}
std::wstring readResult(const fs::path &file){
 std::ifstream stream(file,std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(stream)),{});if(bytes.rfind("\xef\xbb\xbf",0)==0)bytes.erase(0,3);if(bytes.empty() || bytes.size()>8192)return L"lookout setup did not finish. Close OBS and try again.";
 const int length=MultiByteToWideChar(CP_UTF8,0,bytes.data(),int(bytes.size()),nullptr,0);std::wstring result(length,L'\0');MultiByteToWideChar(CP_UTF8,0,bytes.data(),int(bytes.size()),result.data(),length);return result;
}
bool waitForObs(DWORD pid,std::wstring &status,const std::wstring &restartEvent,fs::path &restartPath){
 HANDLE process=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!process){
  if(GetLastError()==ERROR_INVALID_PARAMETER)return true;
  status=L"lookout could not wait for OBS to close. Close OBS and run setup again.";return false;
 }
 wchar_t path[32768]{};DWORD length=32768;
 const bool isObs=QueryFullProcessImageNameW(process,0,path,&length) &&
  _wcsicmp(fs::path(path).filename().c_str(),L"obs64.exe")==0;
 if(!isObs){CloseHandle(process);status=L"The update did not identify its OBS process. Close OBS and run setup again.";return false;}
 if(!restartEvent.empty()){
  HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,restartEvent.c_str());
  if(ready){
   if(SetEvent(ready))restartPath=path;
   CloseHandle(ready);
  }
 }
 const DWORD result=WaitForSingleObject(process,INFINITE);CloseHandle(process);
 if(result==WAIT_OBJECT_0)return true;
 status=L"lookout could not confirm that OBS closed. Run setup again.";return false;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int){
 const std::wstring flags=command;const bool verify=flags.find(L"--verify")!=std::wstring::npos,silent=verify || flags.find(L"--silent")!=std::wstring::npos;
 DWORD obsPid=0;bool queued=false,valid=true;int argc=0;
 bool portable=false,parentRestarts=false;
 std::wstring restartEvent;
 fs::path restartPath;
 auto **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
 if(!argv)return 1;
 for(int i=1;i<argc;++i){
  const std::wstring arg=argv[i];
  if(arg==L"--wait-for-obs"){
   queued=true;
   if(i+1>=argc){valid=false;break;}
   wchar_t *end=nullptr;const auto pid=wcstoul(argv[++i],&end,10);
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
  }else if(arg==L"--restart-portable")portable=true;
  else if(arg==L"--parent-restarts")parentRestarts=true;
 }
 LocalFree(argv);
 if(!valid)return 1;
 if(queued){
  std::wstring status;
  if(!waitForObs(obsPid,status,verify?L"":restartEvent,restartPath)){
   if(!silent)MessageBoxW(nullptr,status.c_str(),L"lookout setup",MB_OK|MB_ICONERROR);
   return 1;
  }
 }
 if(!silent && !queued && flags.find(L"--elevated")==std::wstring::npos && MessageBoxW(nullptr,L"Install lookout for OBS? Close OBS before continuing. Existing settings will be kept.",L"lookout setup",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return 0;
 int result=1;std::wstring status=L"lookout could not extract its installation files.";
 try{
  SetupProgress progress(!silent);
  const auto parent=fs::canonical(fs::temp_directory_path());GUID guid{};wchar_t token[40]{};CoCreateGuid(&guid);StringFromGUID2(guid,token,40);const auto folder=parent/(std::wstring(L"lookout-setup-")+token);
  if(fs::create_directory(folder)){
   if(extract(instance,101,folder/L"payload.zip") && extract(instance,102,folder/L"install.ps1")){
    progress.line(L"Verifying and installing lookout\u2026");
    wchar_t windows[MAX_PATH]{};GetSystemDirectoryW(windows,MAX_PATH);const auto powershell=fs::path(windows)/L"WindowsPowerShell/v1.0/powershell.exe";
    std::wstring cmd=L"\""+powershell.wstring()+L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File \""+(folder/L"install.ps1").wstring()+L"\""+(verify?L" -VerifyOnly":L"");
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
    if(CreateProcessW(powershell.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&startup,&process)){
     WaitForSingleObject(process.hProcess,INFINITE);DWORD code=1;GetExitCodeProcess(process.hProcess,&code);CloseHandle(process.hThread);CloseHandle(process.hProcess);result=int(code);status=readResult(folder/L"result.txt");
    }
   }
   std::error_code error;if(fs::weakly_canonical(folder).parent_path()==parent && folder.filename().wstring().rfind(L"lookout-setup-",0)==0)fs::remove_all(folder,error);
  }
 }catch(const std::exception &){status=L"lookout could not prepare its installation files.";}
 if(result==5 && !verify && flags.find(L"--elevated")==std::wstring::npos){
  wchar_t self[32768]{};GetModuleFileNameW(nullptr,self,32768);
  std::wstring args=silent?L"--elevated --silent":L"--elevated";
  if(!restartPath.empty())args+=L" --parent-restarts";
  SHELLEXECUTEINFOW run{};run.cbSize=sizeof(run);run.fMask=SEE_MASK_NOCLOSEPROCESS;run.lpVerb=L"runas";run.lpFile=self;run.lpParameters=args.c_str();run.nShow=SW_SHOWNORMAL;
  if(ShellExecuteExW(&run) && run.hProcess){
   WaitForSingleObject(run.hProcess,INFINITE);
   DWORD code=1;GetExitCodeProcess(run.hProcess,&code);CloseHandle(run.hProcess);
   if(code || restartPath.empty())return int(code);
   result=0;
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
  status=L"lookout installed, but OBS could not be reopened. Open OBS manually.";
  result=1;
 }
 if(!result && parentRestarts)return 0;
 if(!silent)MessageBoxW(nullptr,status.c_str(),L"lookout setup",MB_OK|(result?MB_ICONERROR:MB_ICONINFORMATION));else std::fwprintf(stderr,L"%ls\n",status.c_str());return result;
}
