//SSHWindow.cpp（仅分发调用，无具体逻辑）
#include "SSHWindow.h"

#include "SSHBasePanel.h"
#include "SSHTermPanel.h"
#include "SSHAppPanel.h"
#include "SSHTermHandle.h"
#include "SSHTerminal.h"
#include "SSHSettings.h"
#include "SSHConnection.h"
#include "SSHLog.h"
#include "SSHLoginModal.h"

static std::mutex g_SSHPanelMutex;
static std::vector<SSHBasePanel*> g_SSHPanelVec;//key：序列，每创建一个面板唯一的序列


// 全局变量转发（实际定义在SSHTermPanel中）
NppData& g_nppData = G_NppSSH_nppData();
HINSTANCE& g_hInst = G_NppSSH_hInst();
//int& iconSize = SSHTermPanel_iconSize();
bool isSubclassTopWnd = true;


/**************（工具函数）***************/
int SSH_PanelVecFindSeqIdByHwnd(HWND hwnd)
{
    if (!hwnd)return -1;
    std::lock_guard<std::mutex> lock(g_SSHPanelMutex);
    for (size_t i = 0; i < g_SSHPanelVec.size(); ++i)
    {
        SSHBasePanel* pBase = g_SSHPanelVec[i];
        if (nullptr == pBase)
            continue;

        HWND panelHwnd = pBase->Get_panelHwnd();
        if (panelHwnd == hwnd) return static_cast<int>(i);
    }
    return -1;
}
void SSH_PanelVecBySeqIdUpdate(int startIndex) {
    for (size_t i = startIndex; i < g_SSHPanelVec.size(); ++i) {
        g_SSHPanelVec[i]->Set_panelSeqId(i);
    }
}
void SSH_PanelVecClearAll()
{
    for (auto* p : g_SSHPanelVec)
    {
        if (!p)
            continue;
        delete p;
    }
    g_SSHPanelVec.clear();
}
/**************（全局处理）***************/
SSHBasePanel* SSH_PanelVecBySeqId(int panelSeqId)
{
    if (panelSeqId < 0 || panelSeqId >= (int)g_SSHPanelVec.size())
        return nullptr;
    return g_SSHPanelVec[panelSeqId];
}
void SSH_PanelVecBySeqIdRemove(int panelSeqId, int panelrealId) {
    SSH_SettingsByRealIdRemove(panelrealId);
    if (panelSeqId < 0 || panelSeqId >= (int)g_SSHPanelVec.size())
    {
        NppSSH_LogInfoAuto("【全局处理】无效序号:" + std::to_string(panelSeqId));
        return;
    }
    {
        std::lock_guard<std::mutex> lock(g_SSHPanelMutex);
        SSHBasePanel* pBase = SSH_PanelVecBySeqId(panelSeqId);
		
        pBase->destroy();
        if (pBase) delete pBase;
        g_SSHPanelVec.erase(g_SSHPanelVec.begin() + panelSeqId);
        // 更新后续元素的 panelSeqId
        SSH_PanelVecBySeqIdUpdate(panelSeqId);
        SSH_SettingsSavePanelCount(SSH_PanelVecSize());
    }
}
SSHTermPanel* SSH_PanelVecBySeqIdGetSSHTermPanel(int panelSeqId)
{
    SSHBasePanel* pBase = SSH_PanelVecBySeqId(panelSeqId);
    if (!pBase) return nullptr;;
    return dynamic_cast<SSHTermPanel*>(pBase);
}
SSHAppPanel* SSH_PanelVecBySeqIdGetSSHBtnPanel(int panelSeqId)
{
    SSHBasePanel* pBase = SSH_PanelVecBySeqId(panelSeqId);
    if (!pBase) return nullptr;;
    return dynamic_cast<SSHAppPanel*>(pBase);
}
int SSH_PanelVecSize() {
    return g_SSHPanelVec.size();
}
int SSH_PanelVecGetInvalidSeqId() {
    if (g_SSHPanelVec.empty()) {
        return 1; // 如果向量为空，第一个可用 ID 是 1
    }

    // 创建一个临时向量来存储所有的 ID
    std::vector<int> ids;
    for (const auto& panel : g_SSHPanelVec) {
        ids.push_back(panel->Get_panelrealId());
    }

    // 排序 ID 列表
    std::sort(ids.begin(), ids.end());

    // 检查是否存在缺失的 ID
    for (size_t i = 0; i < ids.size(); ++i) {
        if (ids[i] != static_cast<int>(i + 1)) {
            return static_cast<int>(i + 1); // 返回缺失的 ID
        }
    }

    // 如果没有缺失的 ID，返回下一个最大 ID
    return ids.back() + 1;
}
bool SSH_PanelVecIsHasConnection() { // 检查活跃连接
    bool hasActiveConnection = false;
    for (auto* panel : g_SSHPanelVec) {
        SSHAppPanel* appPanel = dynamic_cast<SSHAppPanel*>(panel);
        if (appPanel != nullptr && appPanel->hasConnection()) {
            NppSSH_LogInfoAuto(std::to_string(panel->Get_panelSeqId())+"【hasConnection】");
            hasActiveConnection = true;
            break;
        }
        if (panel && panel->Get_isConnected()) {
            NppSSH_LogInfoAuto("【检查活跃连接】");
            hasActiveConnection = true;
            break;
        }
    }
    return hasActiveConnection;
}

//bool SSH_PanelVecIsHasThread() { // 检查活跃连接
//    bool hasActiveThread = false;
//    for (auto* panel : g_SSHPanelVec) {
//        SSHAppPanel* conEmuPanel = dynamic_cast<SSHAppPanel*>(panel);
//        if (conEmuPanel != nullptr && conEmuPanel->isHasActiveThread()) {
//            NppSSH_LogInfoAuto("【检查活跃连接】");
//            hasActiveThread = true;
//
//            break;
//        }
//    }
//    return hasActiveThread;
//}
void SSH_HandAllFree() {
    // 检查活跃连接并直接断开
    //bool hasActiveConnection = SSH_PanelVecIsHasConnection();
    //if (hasActiveConnection) {
    //    for (auto* panel : g_SSHPanelVec) {
    //        if (!panel) continue;
    //        SSHTermPanel* panel =  dynamic_cast<SSHTermPanel*>(panel);
    //        if (panel != nullptr) panel->disconnectSSH();
    //        SSHAppPanel* SSHAppPanel = dynamic_cast<SSHAppPanel*>(panel);
    //        if (SSHAppPanel != nullptr) {  }//待处理如果是SSHAppPanel断开连接
    //    }
    //}
    //SSH_PanelVecIsHasThread();
    SSHConnection_ClearAllSSHConnections();//已在该方法中直接断开连接后清空所有内容
    //SSHTerminal_ClearAllSSHTerminal();
    SSH_PanelVecClearAll();
}


/**************（实际定义在SSHSettings中）***************/
std::wstring SSH_SettingsGetPluginsConfigDir() {
    return SSHSettings_GetPluginsConfigDir();
}
std::wstring SSH_SettingsGetPluginsDir() {//获取插件所在文件夹绝对路径(_T("%s\\plugins"))
    return SSHSettings_GetPluginsDir();
}
void SSH_SettingsSavePanelCount(int count) {
    SSHSettings_SavePanelCount(count); // INI操作转发
}
int SSH_SettingsLoadPanelCount() {
    return SSHSettings_LoadPanelCount();
}
void SSH_SettingsDeleteFile() {
    SSHSettings_DeleteFile();
}
bool SSH_SettingsSavePanelType(int newPanelrealId, PanelType type) {
    return SSHSettings_SavePanelType(newPanelrealId, type);
}
// 读取INI：加载指定面板的类型
//PanelType SSH_LoadPanelTypeFromIni(int panelId) {
//    return SSHSettings_LoadPanelTypeFromIni(panelId);
//}
void SSH_SettingsInitRecreatePanels() {
    SSHSettings_InitRecreatePanels();
}
void SSH_SettingsByRealIdRemove(int panelRealId) {
    SSHSettings_ByRealIdRemove(panelRealId);
}
// 获取全部面板ID与类型有序集合
//std::vector<PanelIdTypeItem> SSH_GetAllPanelIdTypeList() {
//    return SSHSettings_GetAllPanelIdTypeList();
//}
void SSH_SettingsSaveConfigTmpFile(const std::wstring& ExceFile, const std::wstring& ExceComd) {
    SSHSettings_SaveConfigTmpFile(ExceFile, ExceComd);
}
std::wstring SSH_SettingsGetConfigFileExistPath(const std::wstring& ExceFile) {
    return SSHSettings_GetConfigFileExistPath(ExceFile);
}
void SSH_SettingsDeleteConfigFile(const std::wstring& ExceFile) {
    SSHSettings_DeleteConfigFile(ExceFile);
}
std::wstring SSH_SettingsLoadPuttyExePath() {
	return SSHSettings_LoadPuttyExePath();
}
bool SSH_SettingsSavePuttyExePath(const std::wstring& puttyFullExe) {
	return SSHSettings_SavePuttyExePath(puttyFullExe);
}


/**************（实际定义在SSHTermPanel中）***************/
void SSH_PanelInitRecreateSSHTermPanel(int panelSeqId, int panelrealId) {//panelSeqId索引从0开始，panelrealId面板默认标题从1开始
    NppSSH_LogInfoAuto("面板索引="+ std::to_string(panelSeqId) +"面板标题id="+ std::to_string(panelrealId));
    std::lock_guard<std::mutex> lock(g_SSHPanelMutex);
    if (panelSeqId < 0) { panelSeqId = 0;panelrealId = 1; }
    SSHBasePanel* pPanel = new SSHTermPanel(panelSeqId, panelrealId);
    SSHTermPanel_InitRecreatePanel(pPanel);
    g_SSHPanelVec.push_back(pPanel);
}

//HWND SSH_PanelGetLoginPanelHwnd(int panelSeqId) {//暂未使用
//    SSHTermPanel* pPanel = g_SSHPanelVec[panelSeqId];
//    return pPanel->getLoginPanel();        //获得登录面板句柄
//}
HWND SSH_PanelGetPanelHwnd(int panelSeqId) {
    return SSHPanel_GetPanelHwnd(panelSeqId);
}

/**************（实际定义在SSHAppPanle中）***************/
void SSH_PanelInitRecreateSSHAppPanel(int panelSeqId, int panelrealId) {//panelSeqId索引从0开始，panelrealId面板默认标题从1开始
    NppSSH_LogInfoAuto("面板索引=" + std::to_string(panelSeqId) + "面板标题id=" + std::to_string(panelrealId));
    std::lock_guard<std::mutex> lock(g_SSHPanelMutex);
    if (panelSeqId < 0) { panelSeqId = 0;panelrealId = 1; }
    SSHBasePanel* pPanel = new SSHAppPanel(panelSeqId, panelrealId);
    SSHAppPanel_InitRecreatePanel(pPanel);
    g_SSHPanelVec.push_back(pPanel);
}


/**************（实际定义在SSHConnection中）***************/
bool SSH_ConnectionHandle(HWND hWnd, HWND hWaitDlg, std::wstring host, std::wstring port, std::wstring user, std::wstring pass, std::wstring director) {
    return SSHConnection_Handle(hWnd, hWaitDlg, host, port, user, pass, director);   // SSH连接操作转发
}
void SSH_ConnectionDisconnectInner(HWND hWnd) {// 提高效率专用，只是状态断开,没有map映射中移除
    SSHConnection_DisconnectInner(hWnd);
}
void SSH_ConnectionOnDisconn(HWND hWnd) {    // 彻底断开连接（释放资源并从全局map映射中移除）
    SSHConnection_OnDisconn(hWnd);
}
bool SSH_ConnectionIsConn(HWND hWnd) {
    return SSHConnection_IsConn(hWnd);
}
void SSH_ConnectionResetConn(HWND hWnd) {//暂未使用
    SSHConnection_ResetConn(hWnd);
}
bool SSH_ConnectionExecuteCommand(HWND hWnd, const std::string& cmd,bool isSequence) {
    return SSHConnection_ExecuteCommand(hWnd, cmd, isSequence);   // 命令执行转发
}
std::string SSH_ConnectionPanelPrompt(HWND hWnd) {
    return SSHConnection_PanelPrompt(hWnd);
}
void SSH_ConnectionPtySize(HWND hWnd, int cols, int rows) {
    SSHConnection_PtySize(hWnd, cols, rows);
}


/**************（实际定义在SSHLog中）***************/
void NppSSH_Log_Init() {
    SSHLog_Init();
}
void NppSSH_LogDebug(const std::string& event, const std::string& content) {
    SSHLog_Write(LogLevel::LOG_DEBUG, event, content);
}
void NppSSH_LogInfo(const std::string& event, const std::string& content) {
    SSHLog_Write(LogLevel::LOG_INFO, event, content);
}
void NppSSH_LogWarn(const std::string& event, const std::string& content) {
    SSHLog_Write(LogLevel::LOG_WARN, event, content);
}
void NppSSH_LogError(const std::string& event, const std::string& content) {
    SSHLog_Write(LogLevel::LOG_ERROR, event, content);  
}
///// ===================== 日志调用正确测试示例=====================
//// 1. 自动获取当前函数名作为 event（最常用）
//NppSSH_LogInfoAuto("==============测试日志使用开始==========");
//NppSSH_LogInfoAuto("SSH连接成功，Socket与会话已创建");

//// 2. 手动指定 event 名称
//NppSSH_LogInfo("SSH_Handshake", "SSH协议握手完成，服务器响应正常");

//// 3. event 传空字符串（触发兜底 unknown）
//NppSSH_LogInfo("", "用户密码认证通过，登录成功");

//// 4. 错误级别日志（测试）
//NppSSH_LogError("SSH_Connect_Test", "测试错误日志：连接流程正常结束");

//// 5. 调试级别日志
//NppSSH_LogDebug("SSH_Session", "libssh2会话已初始化，阻塞模式开启");

//// 6. 警告级别日志
//NppSSH_LogWarn("SSH_KeepAlive", "测试警告：连接成功，心跳未启动");//支持“\n”换行，例如：心跳\n未启动

//// 7. 输出服务器远程信息（你要的握手/返回内容）
//std::string serverInfo = "服务器主机：" + std::string(host) + " 端口：" + std::to_string(port) + " 用户：" + std::string(user);
//NppSSH_LogInfo("SSH_ServerInfo", serverInfo);

//// 8. event 传空字符串 + 错误级别（兜底测试）
//NppSSH_LogError("", "连接状态已标记为已连接");
//NppSSH_LogInfoAuto("==============测试日志使用结束==========");

/**************（实际定义在SSHTermHandle中）***************/
std::string SSH_TerminalPanelPrompt(HWND hwnd) {
    int panelSeqId = SSH_PanelVecFindSeqIdByHwnd(hwnd);
    if (panelSeqId == -1)return "";
    SSHTermPanel* panel = SSH_PanelVecBySeqIdGetSSHTermPanel(panelSeqId);
    if (panel) {
        SSHTermHandle* SSHTerm = panel->Get_SSHTerminal();
        return SSHTerm->GetPrompt();
    }
	return "";
}
void SSH_TermHandleSetPanelPrompt(HWND hwnd, const std::string prompt) {
    int panelSeqId = SSH_PanelVecFindSeqIdByHwnd(hwnd);
    if (panelSeqId == -1)return;
    SSHTermPanel* panel = SSH_PanelVecBySeqIdGetSSHTermPanel(panelSeqId);
    if (panel) {
        SSHTermHandle* SSHTerm =  panel->Get_SSHTerminal();
        if (!SSHTerm)return;
        std::string _prompt = CleanAnsiEscapeSequences(prompt);
        SSHTerm->SetPrompt(_prompt);
    }
}
void SSH_TermHandleAppendTextHandle(HWND hwnd, const std::string& text) {
    int panelSeqId = SSH_PanelVecFindSeqIdByHwnd(hwnd);
    if (panelSeqId == -1)return;
    SSHTermPanel* panel = SSH_PanelVecBySeqIdGetSSHTermPanel(panelSeqId);
    if (panel) {
        SSHTermHandle* SSHTerm = panel->Get_SSHTerminal();
        if (!SSHTerm)return;
        SSHTerm->AppendOutputText(text);
    }
}
void SSH_TermHandleSetCommandRunning(HWND hwnd, bool isCommandRunning) {
    int panelSeqId = SSH_PanelVecFindSeqIdByHwnd(hwnd);
    if (panelSeqId == -1)return;
    SSHTermPanel* panel = SSH_PanelVecBySeqIdGetSSHTermPanel(panelSeqId);
    if (panel) {
        SSHTermHandle* SSHTerm = panel->Get_SSHTerminal();
        if (!SSHTerm)return;
        SSHTerm->SetIsCommandRunning(isCommandRunning);
        if (!isCommandRunning)
        {
            // 确保在主线程执行UI操作（关键：PostMessage到主窗口，避免线程跨域）
            HWND hEdit = panel->Get_hEditTerm();
            //NppSSH_LogInfoAuto("【修复】修复4444444444444444444444444444444");
            //FixEditInputState_Final(hEdit);
            NppSSH_LogInfoAuto("【命令完全结束】恢复伪终端焦点，可直接输入");

            // ✅ 新增：强制刷新可编辑状态
            PostMessageW(hEdit, WM_KEYDOWN, VK_F5, 0);
        }
    }
}
void SSH_TermHandleExecuteClear(HWND hwnd) {
    int panelSeqId = SSH_PanelVecFindSeqIdByHwnd(hwnd);
    if (panelSeqId == -1)return;
    SSHTermPanel* pPanel = SSH_PanelVecBySeqIdGetSSHTermPanel(panelSeqId);
    if (pPanel) {
        SSHTermHandle* SSHTerm = pPanel->Get_SSHTerminal();
        if (!SSHTerm)return;
        SSHTerm->executeClear();
    }
}

/**************（实际定义在SSHTerminal中）***************/
//HWND SSH_TerminalInitControlPanel(HWND hParent, int panelSeqId) {
//    return SSHTerminal_InitControlPanel(hParent, panelSeqId);
//}
//void SSH_TerminalDisconnectHandle(int panelSeqId) {// 未用
//    SSHTerminal_DisconnectHandle(panelSeqId);
//}
//void SSH_TerminalAppendTextHandle(int panelSeqId, const std::string& text) {
//    SSHTerminal_AppendTextHandle(panelSeqId, text);
//}
//void SSH_TerminalSetPanelPrompt(int panelSeqId, const std::string prompt) {
//    SSHTerminal_SetPanelPrompt(panelSeqId, prompt);
//}
//void SSH_TerminalSetCommandRunning(int panelSeqId, bool isCommandRunning) {
//    SSHTerminal_SetCommandRunning(panelSeqId, isCommandRunning);
//}
//void SSH_TerminalSetEnglishType(int panelSeqId) {
//    SSHTerminal_SetEnglishType(panelSeqId);
//}
//void SSH_TerminalExecuteClear(int panelSeqId) {
//    SSHTerminal_ExecuteClear(panelSeqId);
//}
//std::string SSH_TerminalPanelPrompt(int panelSeqId) {
//    return SSHTerminal_PanelPrompt(panelSeqId);
//}
//void SSH_TerminalBySeqIdRemove(int panelSeqId) {
//    SSHTerminal_BySeqIdRemove(panelSeqId);
//}
//void SSH_TerminalBySeqIdReset(int panelSeqId) {
//    SSHTerminal_BySeqIdReset(panelSeqId);
//}
//void SSH_TerminalResize(HWND hParent, int panelSeqId) {
//    SSHTerminal_Resize(hParent, panelSeqId);
//}



/**************（实际定义在SSHLoginModal中）***************/
HWND SSH_LoginModalWindowsModal(SSHLoginModal* SSHLoginModal) {
    return SSHLoginModal_WindowsModal(SSHLoginModal);
}