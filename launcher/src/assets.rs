use base64::{engine::general_purpose::STANDARD, Engine};
use std::{
    fs::File,
    io::{Cursor, Read},
    path::Path,
};
use zip::ZipArchive;

pub const PNG_LIMIT: usize = 2 * 1024 * 1024;

pub fn minecraft_jar(path: &Path) -> Result<Vec<u8>, String> {
    let file = File::open(path).map_err(|_| "找不到原版 1.8.9 JAR。")?;
    if !file.metadata().map_err(|_| "无法读取 JAR。")?.is_file()
        || file.metadata().map_err(|_| "无法读取 JAR。")?.len() > 128 * 1024 * 1024
    {
        return Err("请选择原版 Java 1.8.9 客户端 JAR。".into());
    }
    let mut zip = ZipArchive::new(file).map_err(|_| "原版 JAR 格式无效。")?;
    let has_client_assets = zip
        .by_name("assets/minecraft/textures/gui/title/minecraft.png")
        .is_ok()
        && zip.by_name("assets/minecraft/lang/en_US.lang").is_ok();
    if !has_client_assets {
        return Err("JAR 不包含 Quartz 需要的 1.8.9 客户端资源。".into());
    }
    let entry = zip
        .by_name("assets/minecraft/textures/entity/steve.png")
        .map_err(|_| "找不到原版 Steve 贴图。")?;
    let steve = png_bytes(entry, false).map_err(|_| "原版 Steve 贴图无法读取。")?;
    Ok(steve)
}

pub fn png_bytes(mut input: impl Read, cape: bool) -> Result<Vec<u8>, String> {
    let mut bytes = Vec::new();
    input
        .by_ref()
        .take(PNG_LIMIT as u64 + 1)
        .read_to_end(&mut bytes)
        .map_err(|_| "无法读取 PNG。")?;
    if bytes.len() > PNG_LIMIT {
        return Err("PNG 文件过大。".into());
    }
    let decoder = png::Decoder::new_with_limits(
        Cursor::new(&bytes),
        png::Limits {
            bytes: 16 * 1024 * 1024,
        },
    );
    let mut reader = decoder.read_info().map_err(|_| "请选择有效的 PNG 图片。")?;
    let (w, h) = reader.info().size();
    let valid = if cape {
        (64..=1024).contains(&w) && Some(w) == h.checked_mul(2)
    } else {
        w == 64 && (h == 32 || h == 64)
    };
    if !valid || reader.info().animation_control.is_some() {
        return Err("皮肤应为静态 64×32 或 64×64 PNG。".into());
    }
    let len = reader.output_buffer_size().ok_or("PNG 尺寸无效。")?;
    reader
        .next_frame(&mut vec![0; len])
        .map_err(|_| "PNG 像素数据损坏。")?;
    reader.finish().map_err(|_| "PNG 数据不完整。")?;
    drop(reader);
    Ok(bytes)
}

pub fn data_url(bytes: &[u8]) -> String {
    format!("data:image/png;base64,{}", STANDARD.encode(bytes))
}
