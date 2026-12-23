#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod account;
mod assets;
mod offline;

use account::{Profile, Session};
use serde::{Deserialize, Serialize};
use std::{
    env,
    fs::{self, File},
    io::Write,
    path::{Path, PathBuf},
    process::Command,
    sync::Mutex,
};
use tauri::{AppHandle, Manager, State};
use tauri_plugin_opener::OpenerExt;

const OFFLINE_NAME_ENV: &str = "QUARTZ_OFFLINE_NAME";
const PROFILE_ENV: [&str; 6] = [
    OFFLINE_NAME_ENV,
    "QUARTZ_PROFILE_NAME",
    "QUARTZ_PROFILE_ID",
    "QUARTZ_PROFILE_SKIN",
    "QUARTZ_PROFILE_CAPE",
    "QUARTZ_PROFILE_SLIM",
];

#[derive(Clone, Copy, Default, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
enum Backend {
    #[default]
    OpenGl,
    Vulkan,
}

impl Backend {
    fn argument(self) -> &'static str {
        match self {
            Self::OpenGl => "--opengl",
            Self::Vulkan => "--vulkan",
        }
    }
}

#[derive(Clone, Default, Serialize, Deserialize)]
#[serde(default)]
struct Settings {
    jar: PathBuf,
    backend: Backend,
    client_id: String,
    offline: offline::Profiles,
}

struct Shared {
    state: Mutex<Runtime>,
    file: PathBuf,
    http: reqwest::Client,
}

#[derive(Default)]
struct Runtime {
    settings: Settings,
    steve: Option<Vec<u8>>,
    resource_status: String,
    jar_revision: u64,
    session: Option<Session>,
    use_microsoft: bool,
    account_status: String,
    code: String,
    epoch: u64,
    working: bool,
    signing_in: bool,
    running: bool,
    game_status: String,
}

#[derive(Serialize)]
struct Snapshot {
    jar: PathBuf,
    backend: Backend,
    resource_status: String,
    resources_ready: bool,
    can_play: bool,
    account: Option<String>,
    offline: offline::Profiles,
    active_name: String,
    using_microsoft: bool,
    account_status: String,
    code: String,
    working: bool,
    signing_in: bool,
    profile_skin: Option<String>,
    slim: bool,
    game_status: String,
    running: bool,
}

impl Runtime {
    fn profile(&self) -> Option<&Profile> {
        self.session
            .as_ref()
            .filter(|s| s.valid())
            .map(|s| &s.profile)
    }
    fn set_jar(&mut self, jar: PathBuf, validated: Result<Vec<u8>, String>) {
        self.settings.jar = jar;
        match validated {
            Ok(png) => {
                self.steve = Some(png);
                self.resource_status = "Quartz 游戏资源已就绪。".into();
            }
            Err(msg) => {
                self.steve = None;
                self.resource_status = msg;
            }
        }
    }
    fn next_account_job(&mut self, message: &str, signing_in: bool) -> u64 {
        self.epoch = self.epoch.wrapping_add(1);
        self.code.clear();
        self.working = true;
        self.signing_in = signing_in;
        self.account_status = message.into();
        self.epoch
    }
    fn finish_account_job(&mut self, epoch: u64, result: Result<Session, String>) {
        if self.epoch != epoch {
            return;
        }
        let signing_in = self.signing_in;
        self.code.clear();
        self.working = false;
        self.signing_in = false;
        self.account_status = match result {
            Ok(session) => {
                let custom = session.profile.skin.is_some();
                self.session = Some(session);
                self.use_microsoft |= signing_in;
                if custom {
                    "正版档案和当前皮肤已同步。".into()
                } else {
                    "正版档案已验证，当前使用默认 Steve。".into()
                }
            }
            Err(error) => error,
        };
    }
}

fn default_jar() -> PathBuf {
    let home = env::var_os(if cfg!(windows) { "APPDATA" } else { "HOME" }).map(PathBuf::from);
    let Some(home) = home else {
        return PathBuf::new();
    };
    let file = ".minecraft/versions/1.8.9/1.8.9.jar";
    let official = home.join(file);
    let sjmcl = home.join(".local/share/SJMCL").join(file);
    if !official.is_file() && sjmcl.is_file() {
        sjmcl
    } else {
        official
    }
}

fn save(file: &Path, value: &Settings) -> Result<(), String> {
    let result = || -> Result<(), Box<dyn std::error::Error>> {
        let folder = file.parent().ok_or("invalid config path")?;
        fs::create_dir_all(folder)?;
        let mut temp = tempfile::NamedTempFile::new_in(folder)?;
        serde_json::to_writer_pretty(temp.as_file_mut(), value)?;
        temp.write_all(b"\n")?;
        temp.persist(file)?;
        Ok(())
    };
    result().map_err(|_| "无法写入启动器设置目录。".into())
}

#[tauri::command]
fn snapshot(shared: State<'_, Shared>) -> Snapshot {
    let state = shared.state.lock().unwrap();
    let profile = state.profile();
    let active = profile.filter(|_| state.use_microsoft);
    Snapshot {
        jar: state.settings.jar.clone(),
        backend: state.settings.backend,
        resource_status: state.resource_status.clone(),
        resources_ready: state.steve.is_some(),
        can_play: state.steve.is_some() && !state.running && !state.working,
        account: profile.map(|p| p.name.clone()),
        offline: state.settings.offline.clone(),
        active_name: active
            .map(|p| &p.name)
            .unwrap_or(&state.settings.offline.selected)
            .clone(),
        using_microsoft: active.is_some(),
        account_status: state.account_status.clone(),
        code: state.code.clone(),
        working: state.working,
        signing_in: state.signing_in,
        profile_skin: active
            .and_then(|p| p.skin.as_ref())
            .or(state.steve.as_ref())
            .map(|bytes| assets::data_url(bytes)),
        slim: active.is_some_and(|p| p.slim && p.skin.is_some()),
        game_status: state.game_status.clone(),
        running: state.running,
    }
}

#[tauri::command]
fn change_offline(change: offline::Change, shared: State<'_, Shared>) -> Result<(), String> {
    let mut state = shared.state.lock().unwrap();
    if state.running || state.working {
        return Err("请等待游戏退出或账号操作完成。".into());
    }
    let mut settings = state.settings.clone();
    let selects = !matches!(&change, offline::Change::Remove(_));
    settings.offline.apply(change)?;
    save(&shared.file, &settings)?;
    state.settings = settings;
    if selects {
        state.use_microsoft = false;
    }
    Ok(())
}

#[tauri::command]
fn use_microsoft_profile(shared: State<'_, Shared>) -> Result<(), String> {
    let mut state = shared.state.lock().unwrap();
    if state.running || state.working {
        return Err("请等待游戏退出或账号操作完成。".into());
    }
    if state.profile().is_none() {
        return Err("Microsoft 会话已失效，请重新登录。".into());
    }
    state.use_microsoft = true;
    Ok(())
}

#[tauri::command]
async fn set_jar(app: AppHandle, jar: PathBuf) -> Result<(), String> {
    let shared = app.state::<Shared>();
    let revision = {
        let mut state = shared.state.lock().unwrap();
        if state.running {
            return Err("请先退出 Quartz，再更换资源文件。".into());
        }
        state.jar_revision = state.jar_revision.wrapping_add(1);
        state.jar_revision
    };
    let path = jar.clone();
    let steve = tauri::async_runtime::spawn_blocking(move || assets::minecraft_jar(&path))
        .await
        .map_err(|_| "无法读取资源文件。")??;
    let mut state = shared.state.lock().unwrap();
    if state.running || state.jar_revision != revision {
        return Err("资源配置已变更，请重试。".into());
    }
    let mut settings = state.settings.clone();
    settings.jar = jar.clone();
    save(&shared.file, &settings)?;
    state.set_jar(jar, Ok(steve));
    Ok(())
}

#[tauri::command]
fn set_backend(backend: Backend, shared: State<'_, Shared>) -> Result<(), String> {
    let mut state = shared.state.lock().unwrap();
    if state.running {
        return Err("请先退出 Quartz，再更改渲染后端。".into());
    }
    let mut settings = state.settings.clone();
    settings.backend = backend;
    save(&shared.file, &settings)?;
    state.settings = settings;
    Ok(())
}

#[tauri::command]
fn client_id(shared: State<'_, Shared>) -> String {
    shared.state.lock().unwrap().settings.client_id.clone()
}

#[tauri::command]
fn configure_client(id: String, shared: State<'_, Shared>) -> Result<(), String> {
    let id = id.trim();
    if !id.is_empty() && !account::valid_client_id(id) {
        return Err("请输入有效的公共应用客户端 ID。".into());
    }
    let mut state = shared.state.lock().unwrap();
    state.settings.client_id = id.into();
    save(&shared.file, &state.settings)
}

#[tauri::command]
fn sign_in(app: AppHandle) -> Result<(), String> {
    let shared = app.state::<Shared>();
    let mut state = shared.state.lock().unwrap();
    if state.working || state.running {
        return Ok(());
    }
    let client = env::var("QUARTZ_MICROSOFT_CLIENT_ID")
        .ok()
        .map(|s| s.trim().to_owned())
        .filter(|s| !s.is_empty())
        .unwrap_or_else(|| state.settings.client_id.clone());
    if !account::valid_client_id(&client) {
        return Err("请先在「应用配置」填写已获授权的 Microsoft 应用客户端 ID。".into());
    }
    state.session = None;
    let epoch = state.next_account_job("正在请求微软设备登录码…", true);
    let http = shared.http.clone();
    drop(state);
    drop(shared);
    tauri::async_runtime::spawn(async move {
        let result = account::sign_in(&http, &client, |message, code| {
            let shared = app.state::<Shared>();
            let mut state = shared.state.lock().unwrap();
            if state.epoch != epoch {
                return false;
            }
            state.account_status = message.into();
            state.code = code.into();
            true
        })
        .await;
        app.state::<Shared>()
            .state
            .lock()
            .unwrap()
            .finish_account_job(epoch, result);
    });
    Ok(())
}

#[tauri::command]
fn sign_out(shared: State<'_, Shared>) {
    let mut state = shared.state.lock().unwrap();
    state.epoch = state.epoch.wrapping_add(1);
    state.working = false;
    state.signing_in = false;
    state.session = None;
    state.use_microsoft = false;
    state.code.clear();
    state.account_status.clear();
}

#[tauri::command]
fn open_device_page(app: AppHandle) -> Result<(), String> {
    app.opener()
        .open_url(account::DEVICE_PAGE, None::<String>)
        .map_err(|_| "无法打开浏览器，请手动访问 microsoft.com/devicelogin。".into())
}

#[tauri::command]
fn update_skin(app: AppHandle, path: Option<PathBuf>, slim: Option<bool>) -> Result<(), String> {
    let shared = app.state::<Shared>();
    let mut state = shared.state.lock().unwrap();
    if state.working || state.running {
        return Ok(());
    }
    let session = state
        .session
        .as_ref()
        .filter(|s| s.valid())
        .cloned()
        .ok_or("请先登录正版 Minecraft 账号。")?;
    let epoch = state.next_account_job(
        if path.is_some() {
            "正在更新账号皮肤…"
        } else {
            "正在读取 Minecraft 档案…"
        },
        false,
    );
    let http = shared.http.clone();
    drop(state);
    drop(shared);
    tauri::async_runtime::spawn(async move {
        let result = async {
            let upload = if let Some(path) = path {
                let png = tauri::async_runtime::spawn_blocking(move || {
                    let input = File::open(path).map_err(|_| "无法打开所选皮肤。".to_owned())?;
                    assets::png_bytes(input, false)
                })
                .await
                .map_err(|_| "无法读取皮肤文件。")??;
                Some((png, slim.unwrap_or(false)))
            } else {
                None
            };
            account::refresh(&http, session, upload).await
        }
        .await;
        app.state::<Shared>()
            .state
            .lock()
            .unwrap()
            .finish_account_job(epoch, result);
    });
    Ok(())
}

fn game_executable(launcher: &Path) -> PathBuf {
    launcher.with_file_name(if cfg!(windows) {
        "quartz.exe"
    } else {
        "quartz"
    })
}

fn game_command(
    executable: &Path,
    jar: &Path,
    backend: Backend,
    offline_name: &str,
    profile: Option<Profile>,
) -> Result<(Command, tempfile::TempDir), String> {
    let textures = tempfile::tempdir().map_err(|_| "无法创建游戏临时目录。")?;
    let mut command = Command::new(executable);
    command.arg(jar).arg(backend.argument());
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        const CREATE_NO_WINDOW: u32 = 0x08000000;
        command.creation_flags(CREATE_NO_WINDOW);
    }
    for key in PROFILE_ENV {
        command.env_remove(key);
    }
    if let Some(profile) = profile {
        command
            .env("QUARTZ_PROFILE_NAME", profile.name)
            .env("QUARTZ_PROFILE_ID", profile.id);
        for (key, name, bytes) in [
            ("QUARTZ_PROFILE_SKIN", "skin.png", profile.skin),
            ("QUARTZ_PROFILE_CAPE", "cape.png", profile.cape),
        ] {
            if let Some(bytes) = bytes {
                let file = textures.path().join(name);
                fs::write(&file, bytes).map_err(|_| "无法准备账号纹理。")?;
                command.env(key, file);
                if name == "skin.png" {
                    command.env("QUARTZ_PROFILE_SLIM", if profile.slim { "1" } else { "0" });
                }
            }
        }
    } else {
        command.env(OFFLINE_NAME_ENV, offline_name);
    }
    Ok((command, textures))
}

#[tauri::command]
fn play(app: AppHandle) -> Result<(), String> {
    let shared = app.state::<Shared>();
    let mut state = shared.state.lock().unwrap();
    if state.running || state.working {
        return Ok(());
    }
    if state.steve.is_none() {
        return Err("请先在设置里选择 1.8.9 资源文件。".into());
    }
    let settings = state.settings.clone();
    let profile = state.profile().filter(|_| state.use_microsoft).cloned();
    let launcher = env::current_exe().map_err(|_| "无法定位启动器。")?;
    let executable = game_executable(&launcher);
    if !executable.is_file() {
        return Err("启动器旁边找不到 Quartz 游戏程序。".into());
    }
    state.running = true;
    state.game_status = "正在启动 Quartz…".into();
    drop(state);
    drop(shared);
    tauri::async_runtime::spawn_blocking(move || {
        let result = (|| -> Result<String, String> {
            let jar = std::path::absolute(&settings.jar).map_err(|_| "找不到原版 1.8.9 JAR。")?;
            let (mut command, _textures) = game_command(
                &executable,
                &jar,
                settings.backend,
                &settings.offline.selected,
                profile,
            )?;
            let mut child = command.spawn().map_err(|e| format!("游戏无法启动：{e}"))?;
            app.state::<Shared>().state.lock().unwrap().game_status = "游戏运行中".into();
            let result = child.wait().map_err(|e| format!("无法等待游戏退出：{e}"))?;
            Ok(if result.success() {
                "游戏已退出。".into()
            } else {
                format!("游戏已退出：{result}")
            })
        })();
        let shared = app.state::<Shared>();
        let mut state = shared.state.lock().unwrap();
        state.game_status = result.unwrap_or_else(|error| error);
        state.running = false;
    });
    Ok(())
}

fn main() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_opener::init())
        .setup(|app| {
            let file = app.path().app_config_dir()?.join("settings.json");
            let mut settings: Settings = fs::read(&file)
                .ok()
                .and_then(|bytes| serde_json::from_slice(&bytes).ok())
                .unwrap_or_default();
            if settings.jar.as_os_str().is_empty() {
                settings.jar = default_jar();
            }
            settings.offline.normalize();
            let jar = settings.jar.clone();
            let mut state = Runtime {
                settings,
                ..Default::default()
            };
            state.set_jar(jar.clone(), assets::minecraft_jar(&jar));
            app.manage(Shared {
                file,
                http: account::client()?,
                state: Mutex::new(state),
            });
            Ok(())
        })
        .on_window_event(|window, event| {
            if let tauri::WindowEvent::CloseRequested { api, .. } = event {
                let shared = window.state::<Shared>();
                let mut state = shared.state.lock().unwrap();
                if state.running {
                    api.prevent_close();
                    state.game_status = "请先退出游戏。".into();
                }
            }
        })
        .invoke_handler(tauri::generate_handler![
            snapshot,
            change_offline,
            use_microsoft_profile,
            set_jar,
            set_backend,
            client_id,
            configure_client,
            sign_in,
            sign_out,
            open_device_page,
            update_skin,
            play
        ])
        .run(tauri::generate_context!())
        .expect("Quartz Launcher could not open its window");
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn offline_handoff_clears_inherited_identity_and_preserves_paths() {
        let exe = Path::new("app/quartz");
        let jar = Path::new("path with spaces/client.jar");
        let (command, _) = game_command(exe, jar, Backend::Vulkan, "Quartz_123", None).unwrap();
        assert_eq!(
            command.get_args().collect::<Vec<_>>(),
            [jar.as_os_str(), "--vulkan".as_ref()]
        );
        assert!(command.get_envs().all(|(key, value)| {
            if key == OFFLINE_NAME_ENV {
                value == Some(std::ffi::OsStr::new("Quartz_123"))
            } else {
                PROFILE_ENV.contains(&key.to_str().unwrap()) && value.is_none()
            }
        }));
        assert_eq!(command.get_envs().count(), PROFILE_ENV.len());
    }

    #[test]
    fn game_gets_skin_files_but_no_account_token() {
        let profile = Profile {
            name: "Steve".into(),
            id: "00".repeat(16),
            skin: Some(vec![9, 8, 7]),
            cape: None,
            slim: true,
        };
        let (command, dir) = game_command(
            Path::new("quartz"),
            Path::new("client.jar"),
            Backend::OpenGl,
            "Quartz_123",
            Some(profile),
        )
        .unwrap();
        assert_eq!(fs::read(dir.path().join("skin.png")).unwrap(), [9, 8, 7]);
        assert!(command
            .get_envs()
            .any(|(key, value)| key == OFFLINE_NAME_ENV && value.is_none()));
        assert!(command.get_envs().all(|(key, _)| PROFILE_ENV
            .iter()
            .any(|known| key == std::ffi::OsStr::new(known))));
    }
}
