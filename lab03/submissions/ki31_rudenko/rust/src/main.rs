use std::process::ExitCode;

/// Повертає рядки, що містять шаблон, разом з їхніми номерами (з 1).
fn find_matches<'a>(pattern: &str, content: &'a str) -> Vec<(usize, &'a str)> {
    content
        .lines()
        .enumerate()
        .filter(|(_, line)| line.contains(pattern))
        .map(|(index, line)| (index + 1, line))
        .collect()
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("Використання: {} ШАБЛОН ФАЙЛ", args[0]);
        return ExitCode::from(2);
    }

    let content = match std::fs::read_to_string(&args[2]) {
        Ok(text) => text,
        Err(e) => {
            eprintln!("{}: {}", args[2], e);
            return ExitCode::from(2);
        }
    };

    let matches = find_matches(&args[1], &content);
    for (number, line) in &matches {
        println!("{number}:{line}");
    }

    if matches.is_empty() {
        ExitCode::from(1)
    } else {
        ExitCode::SUCCESS
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn finds_substring() {
        let text = "перший\nрядок з malloc\n";
        assert_eq!(find_matches("malloc", text), vec![(2, "рядок з malloc")]);
    }

    #[test]
    fn returns_nothing_without_match() {
        assert!(find_matches("free", "перший\nдругий\n").is_empty());
    }
}
