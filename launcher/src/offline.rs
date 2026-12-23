use serde::{Deserialize, Serialize};

const DEFAULT: &str = "Steve";
const LIMIT: usize = 32;

#[derive(Clone, Serialize, Deserialize)]
#[serde(default)]
pub struct Profiles {
    pub names: Vec<String>,
    pub selected: String,
}

impl Default for Profiles {
    fn default() -> Self {
        Self {
            names: vec![DEFAULT.into()],
            selected: DEFAULT.into(),
        }
    }
}

#[derive(Deserialize)]
#[serde(tag = "kind", content = "name", rename_all = "snake_case")]
pub enum Change {
    Add(String),
    Select(String),
    Remove(String),
}

fn valid_name(name: &str) -> bool {
    (1..=16).contains(&name.len()) && name.bytes().all(|c| c.is_ascii_alphanumeric() || c == b'_')
}

impl Profiles {
    pub fn normalize(&mut self) {
        let mut names = vec![DEFAULT.to_owned()];
        for name in self.names.drain(..) {
            if names.len() == LIMIT {
                break;
            }
            if valid_name(&name) && !names.iter().any(|old| old.eq_ignore_ascii_case(&name)) {
                names.push(name);
            }
        }
        self.selected = names
            .iter()
            .find(|name| name.eq_ignore_ascii_case(&self.selected))
            .cloned()
            .unwrap_or_else(|| DEFAULT.into());
        self.names = names;
    }

    pub fn apply(&mut self, change: Change) -> Result<(), String> {
        match change {
            Change::Add(name) => {
                let name = name.trim();
                if !valid_name(name) {
                    return Err("昵称需为 1–16 个英文字母、数字或下划线。".into());
                }
                if self.names.iter().any(|old| old.eq_ignore_ascii_case(name)) {
                    return Err("已经有这个昵称的离线档案。".into());
                }
                if self.names.len() >= LIMIT {
                    return Err("本机最多可保存 32 个离线档案。".into());
                }
                self.names.push(name.into());
                self.selected = name.into();
            }
            Change::Select(name) => {
                if !self.names.contains(&name) {
                    return Err("找不到这个离线档案。".into());
                }
                self.selected = name;
            }
            Change::Remove(name) => {
                if name == DEFAULT {
                    return Err("Steve 是默认离线档案，不能移除。".into());
                }
                let index = self
                    .names
                    .iter()
                    .position(|old| old == &name)
                    .ok_or("找不到这个离线档案。")?;
                self.names.remove(index);
                if self.selected == name {
                    self.selected = DEFAULT.into();
                }
            }
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn profiles_survive_restart_and_fall_back_after_removal() {
        let mut profiles = Profiles::default();
        assert!(profiles.apply(Change::Add("bad name".into())).is_err());
        profiles.apply(Change::Add("Quartz_123".into())).unwrap();
        assert!(profiles.apply(Change::Add("quartz_123".into())).is_err());
        let json = serde_json::to_string(&profiles).unwrap();
        let mut restored: Profiles = serde_json::from_str(&json).unwrap();
        restored.normalize();
        assert_eq!(restored.selected, "Quartz_123");
        restored.apply(Change::Remove("Quartz_123".into())).unwrap();
        assert_eq!(restored.selected, DEFAULT);
        assert!(restored.apply(Change::Remove(DEFAULT.into())).is_err());
    }
}
