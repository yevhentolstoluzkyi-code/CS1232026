use std::env;
use std::fs::File;
use std::io::{BufRead, BufReader};
use std::process::exit;

fn main() {
    let args: Vec<String> = env::args().collect();

    if args.len() != 3 {
        eprintln!("Usage: minigrep PATTERN FILE");
        exit(2);
    }

    let file = match File::open(&args[2]) {
        Ok(f) => f,
        Err(_) => {
            eprintln!("Cannot open file");
            exit(2);
        }
    };

    let mut found = false;

    for (n, line) in BufReader::new(file).lines().enumerate() {
        match line {
            Ok(s) => {
                if s.contains(&args[1]) {
                    println!("{}:{}", n + 1, s);
                    found = true;
                }
            }
            Err(_) => {
                eprintln!("Cannot read file");
                exit(2);
            }
        }
    }

    exit(if found { 0 } else { 1 });
}

#[cfg(test)]
mod tests {
    #[test]
    fn finds_substring() {
        assert!("hello world".contains("world"));
    }
}
