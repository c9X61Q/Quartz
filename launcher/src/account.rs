use crate::assets::{png_bytes, PNG_LIMIT};
use reqwest::{Client, RequestBuilder, StatusCode, Url};
use serde_json::{json, Value};
use std::time::{Duration, Instant};
use tokio::time::sleep;

pub const DEVICE_PAGE: &str = "https://www.microsoft.com/devicelogin";
const DEVICE: &str = "https://login.microsoftonline.com/consumers/oauth2/v2.0/devicecode";
const TOKEN: &str = "https://login.microsoftonline.com/consumers/oauth2/v2.0/token";
const XBOX: &str = "https://user.auth.xboxlive.com/user/authenticate";
const XSTS: &str = "https://xsts.auth.xboxlive.com/xsts/authorize";
const LOGIN: &str = "https://api.minecraftservices.com/authentication/login_with_xbox";
const ENTITLEMENTS: &str = "https://api.minecraftservices.com/entitlements/mcstore";
const PROFILE: &str = "https://api.minecraftservices.com/minecraft/profile";
const UPLOAD: &str = "https://api.minecraftservices.com/minecraft/profile/skins";

#[derive(Clone, Default)]
pub struct Profile {
    pub name: String,
    pub id: String,
    pub skin: Option<Vec<u8>>,
    pub cape: Option<Vec<u8>>,
    pub slim: bool,
}

#[derive(Clone)]
pub struct Session {
    pub profile: Profile,
    token: String,
    expiry: Instant,
}

impl Session {
    pub fn valid(&self) -> bool {
        Instant::now() < self.expiry
    }
}

pub fn client() -> Result<Client, reqwest::Error> {
    Client::builder()
        .timeout(Duration::from_secs(15))
        .redirect(reqwest::redirect::Policy::none())
        .user_agent("Quartz-Minecraft-Client")
        .build()
}

pub fn valid_client_id(id: &str) -> bool {
    let bytes = id.as_bytes();
    bytes.len() == 36
        && bytes.iter().enumerate().all(|(i, c)| {
            if matches!(i, 8 | 13 | 18 | 23) {
                *c == b'-'
            } else {
                c.is_ascii_hexdigit()
            }
        })
}

async fn response(req: RequestBuilder) -> reqwest::Result<(StatusCode, Vec<u8>)> {
    let mut res = req.send().await?;
    let status = res.status();
    let mut bytes = Vec::new();
    while let Some(chunk) = res.chunk().await? {
        if bytes.len() + chunk.len() > PNG_LIMIT {
            return Ok((StatusCode::PAYLOAD_TOO_LARGE, Vec::new()));
        }
        bytes.extend_from_slice(&chunk);
    }
    Ok((status, bytes))
}

async fn object(req: RequestBuilder) -> Result<(StatusCode, Value), String> {
    let (status, body) = response(req.header("Accept", "application/json"))
        .await
        .map_err(|_| "网络请求失败。请检查连接后重试。")?;
    Ok((status, serde_json::from_slice(&body).unwrap_or(Value::Null)))
}

async fn exchange(req: RequestBuilder, failure: &str) -> Result<Value, String> {
    let (status, body) = object(req).await?;
    if !status.is_success() || !body.is_object() {
        return Err(failure.into());
    }
    Ok(body)
}

fn text<'a>(body: &'a Value, key: &str) -> &'a str {
    body[key].as_str().unwrap_or_default()
}

pub async fn sign_in(
    http: &Client,
    id: &str,
    mut status: impl FnMut(&str, &str) -> bool,
) -> Result<Session, String> {
    let body = exchange(
        http.post(DEVICE)
            .form(&[("client_id", id), ("scope", "XboxLive.SignIn")]),
        "无法申请微软登录码。请检查应用 ID、公共客户端设置和网络。",
    )
    .await?;
    let device = text(&body, "device_code");
    let code = text(&body, "user_code");
    let seconds = body["expires_in"].as_u64().unwrap_or_default();
    if device.is_empty() || code.is_empty() || code.len() > 64 || seconds == 0 {
        return Err("微软返回了无效的设备登录码。".into());
    }
    let expires = Instant::now() + Duration::from_secs(seconds.min(1200));
    let mut interval = body["interval"].as_u64().unwrap_or(5).clamp(1, 120);
    let msa = loop {
        if !status("请在微软官网登录并输入设备代码。", code) {
            return Err("登录已取消。".into());
        }
        sleep(Duration::from_secs(interval).min(expires.saturating_duration_since(Instant::now())))
            .await;
        if Instant::now() >= expires {
            return Err("微软登录码已过期。".into());
        }
        if !status("请在微软官网登录并输入设备代码。", code) {
            return Err("登录已取消。".into());
        }
        let request = http.post(TOKEN).form(&[
            ("grant_type", "urn:ietf:params:oauth:grant-type:device_code"),
            ("client_id", id),
            ("device_code", device),
        ]);
        let (reply, token) = match object(request).await {
            Ok(data) => data,
            Err(_) => {
                interval = (interval + 5).min(120);
                continue;
            }
        };
        let access = text(&token, "access_token");
        if reply.is_success() && !access.is_empty() {
            break access.to_owned();
        }
        match text(&token, "error") {
            "authorization_pending" => {}
            "slow_down" => interval = (interval + 5).min(120),
            "authorization_declined" => return Err("微软登录已取消。".into()),
            "expired_token" => return Err("微软登录码已过期。".into()),
            _ if reply.as_u16() == 429 => interval = (interval + 5).min(120),
            _ => return Err("微软没有完成登录，请检查应用配置。".into()),
        }
    };
    if !status("正在验证 Xbox 和 Minecraft 账号…", "") {
        return Err("登录已取消。".into());
    }
    let xbox_failure = "Xbox 登录失败。请确认微软账号已建立 Xbox 档案。";
    let xbox = exchange(http.post(XBOX).json(&json!({
        "Properties": { "AuthMethod":"RPS","SiteName":"user.auth.xboxlive.com","RpsTicket":format!("d={msa}") },
        "RelyingParty":"http://auth.xboxlive.com","TokenType":"JWT"
    })), xbox_failure).await?;
    let xbox_token = text(&xbox, "Token");
    if xbox_token.is_empty() {
        return Err(xbox_failure.into());
    }
    let xsts_failure = "Xbox 未授权 Minecraft 登录，请检查 Xbox 档案及家庭账户设置。";
    let xsts = exchange(
        http.post(XSTS).json(&json!({
            "Properties":{"SandboxId":"RETAIL","UserTokens":[xbox_token]},
            "RelyingParty":"rp://api.minecraftservices.com/","TokenType":"JWT"
        })),
        xsts_failure,
    )
    .await?;
    let user_hash = text(&xsts["DisplayClaims"]["xui"][0], "uhs");
    let xsts_token = text(&xsts, "Token");
    if user_hash.is_empty() || xsts_token.is_empty() {
        return Err(xsts_failure.into());
    }
    let (reply, auth) = object(http.post(LOGIN).json(&json!({
        "identityToken":format!("XBL3.0 x={user_hash};{xsts_token}")
    })))
    .await?;
    if reply == StatusCode::FORBIDDEN {
        return Err("Minecraft 拒绝了应用登录，请确认该应用已获 Minecraft Java API 授权。".into());
    }
    let token = text(&auth, "access_token");
    let ttl = auth["expires_in"].as_u64().unwrap_or_default();
    if !reply.is_success() || token.is_empty() || ttl == 0 {
        return Err("Minecraft 登录失败，未获得有效的游戏会话。".into());
    }
    let expiry = Instant::now() + Duration::from_secs(ttl.min(86400));
    let items = exchange(
        http.get(ENTITLEMENTS).bearer_auth(token),
        "无法验证 Minecraft Java 版的游戏资格。",
    )
    .await?;
    if !items["items"].as_array().is_some_and(|items| {
        items
            .iter()
            .any(|item| matches!(text(item, "name"), "product_minecraft" | "game_minecraft"))
    }) {
        return Err("该账号没有可验证的 Minecraft Java 版游戏资格。".into());
    }
    Ok(Session {
        profile: profile(http, token).await?,
        token: token.into(),
        expiry,
    })
}

fn texture(entry: &Value) -> Option<Url> {
    let mut url = Url::parse(text(entry, "url")).ok()?;
    let path = url.path().strip_prefix("/texture/")?;
    if !matches!(url.scheme(), "https" | "http")
        || url.host_str() != Some("textures.minecraft.net")
        || url.port().is_some()
        || url.query().is_some()
        || url.fragment().is_some()
        || !url.username().is_empty()
        || url.password().is_some()
        || !(32..=128).contains(&path.len())
        || !path.as_bytes().iter().all(u8::is_ascii_hexdigit)
    {
        return None;
    }
    url.set_scheme("https").ok()?;
    Some(url)
}

fn active(arr: &Value) -> Option<&Value> {
    arr.as_array()?
        .iter()
        .find(|entry| text(entry, "state") == "ACTIVE")
}

async fn download(http: &Client, entry: Option<&Value>, cape: bool) -> Option<Vec<u8>> {
    let (status, bytes) = response(http.get(texture(entry?)?)).await.ok()?;
    if !status.is_success() {
        return None;
    }
    png_bytes(bytes.as_slice(), cape).ok()
}

async fn profile(http: &Client, token: &str) -> Result<Profile, String> {
    let invalid = "未找到有效的 Minecraft Java 版档案。";
    let p = exchange(http.get(PROFILE).bearer_auth(token), invalid).await?;
    let (name, id) = (text(&p, "name"), text(&p, "id"));
    if !(1..=16).contains(&name.len())
        || !name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_')
        || id.len() != 32
        || !id.bytes().all(|c| c.is_ascii_hexdigit())
    {
        return Err(invalid.into());
    }
    let active_skin = active(&p["skins"]);
    let skin = download(http, active_skin, false).await;
    let slim = skin.is_some() && active_skin.is_some_and(|p| text(p, "variant") == "SLIM");
    Ok(Profile {
        name: name.into(),
        id: id.into(),
        skin,
        slim,
        cape: download(http, active(&p["capes"]), true).await,
    })
}

pub async fn refresh(
    http: &Client,
    mut session: Session,
    upload: Option<(Vec<u8>, bool)>,
) -> Result<Session, String> {
    if !session.valid() {
        return Err("会话已过期，请重新登录。".into());
    }
    if let Some((png, slim)) = upload {
        let file = reqwest::multipart::Part::bytes(png)
            .file_name("skin.png")
            .mime_str("image/png")
            .map_err(|_| "无法准备皮肤文件。")?;
        let form = reqwest::multipart::Form::new()
            .text("variant", if slim { "slim" } else { "classic" })
            .part("file", file);
        let (status, _) = response(
            http.post(UPLOAD)
                .bearer_auth(&session.token)
                .multipart(form),
        )
        .await
        .map_err(|_| "无法上传皮肤，请检查网络。")?;
        if !status.is_success() {
            return Err("Minecraft 没有接受皮肤更新。请检查会话和图片格式。".into());
        }
    }
    session.profile = profile(http, &session.token).await?;
    Ok(session)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn only_official_texture_paths_are_accepted() {
        let path = "abcdef0123456789".repeat(4);
        let accepted =
            texture(&json!({"url": format!("http://textures.minecraft.net/texture/{path}")}))
                .unwrap();
        assert_eq!(accepted.scheme(), "https");
        for suffix in [
            format!("https://textures.minecraft.net.example/texture/{path}"),
            format!("https://textures.minecraft.net/texture/{path}?x=1"),
            format!("https://user@textures.minecraft.net/texture/{path}"),
            format!("https://textures.minecraft.net:8443/texture/{path}"),
        ] {
            assert!(texture(&json!({"url": suffix})).is_none());
        }
    }

    #[test]
    fn client_id_requires_a_public_uuid() {
        assert!(valid_client_id("cf44aa08-1634-4def-8000-008324055dac"));
        assert!(!valid_client_id("secret"));
        assert!(!valid_client_id("cf44aa081634-4def-8000-008324055dac-"));
    }
}
