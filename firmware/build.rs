fn main() {
    // Version kommt aus der CI (N8_VERSION=v0.5.0), lokal „dev“ – „dev“ holt nie selbst Updates
    println!("cargo:rerun-if-env-changed=N8_VERSION");
    println!("cargo:rerun-if-env-changed=N8_ENV");
    embuild::espidf::sysenv::output();
}
