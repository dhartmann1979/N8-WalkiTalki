fn main() {
    // Alle Schriftgrößen, die die Oberfläche je nach Displaygröße nutzt, als Bitmap einbetten (sonst
    // skaliert der Renderer die nächstliegende Größe und die Schrift wird unscharf).
    if std::env::var_os("SLINT_FONT_SIZES").is_none() {
        std::env::set_var("SLINT_FONT_SIZES", "12,14,16,18,20,24,28,40");
    }
    println!("cargo:rerun-if-env-changed=SLINT_FONT_SIZES");
    // Schriften und Bilder werden für den Software-Renderer eingebettet (Gerät ohne Dateisystem)
    let cfg = slint_build::CompilerConfiguration::new()
        .embed_resources(slint_build::EmbedResourcesKind::EmbedForSoftwareRenderer);
    slint_build::compile_with_config("ui/app.slint", cfg).expect("Slint-Oberfläche übersetzen");
}
