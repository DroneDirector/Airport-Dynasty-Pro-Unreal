# The announcer's voice pack (Kokoro-82M, Apache 2.0; the quantised ONNX build from kokoro-onnx, MIT; misaki's British
# dictionary, Apache 2.0) into Content/Voice, where the game reads it and the release ships it. Run once per checkout.
$ErrorActionPreference = 'Stop'
$D = Join-Path $PSScriptRoot '..\Content\Voice'
New-Item -ItemType Directory -Force $D | Out-Null
$B = 'https://github.com/DroneDirector/Microsoft-Flight-Simulator-Projects/releases/download/amp-voice-pack-2'
foreach ($f in 'pack.json', 'NOTICE.txt', 'LICENSE-Kokoro-Apache-2.0.txt', 'LICENSE-kokoro-onnx-MIT.txt', 'LICENSE-misaki-Apache-2.0.txt', 'lexicon-gb.json.gz', 'voice-bf_emma.bin',
  # the crew's own voices (owner 2026-11-21: the pushback talk - each crew member, pilot and controller their own voice)
  'voice-bm_george.bin', 'voice-bm_lewis.bin', 'voice-bm_daniel.bin', 'voice-bm_fable.bin', 'voice-bf_alice.bin', 'voice-bf_isabella.bin', 'voice-bf_lily.bin', 'voice-am_michael.bin', 'voice-am_adam.bin', 'voice-af_sarah.bin') {
  $o = Join-Path $D $f
  if (-not (Test-Path $o)) { Write-Host "Getting $f"; Invoke-WebRequest "$B/$f" -OutFile $o -UseBasicParsing }
}
# the full-precision model (kokoro-onnx's release, MIT; the model Apache 2.0): several times faster than the 8-bit one
# on a PC's processor
$o = Join-Path $D 'kokoro-v1.0.onnx'
if (-not (Test-Path $o)) { Write-Host 'Getting kokoro-v1.0.onnx'; Invoke-WebRequest 'https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0/kokoro-v1.0.onnx' -OutFile $o -UseBasicParsing }
# Chatterbox, every NPC's voice (Resemble AI, MIT; onnx-community/chatterbox-ONNX, MIT): the three graphs the game runs,
# each re-saved with its weights inside (NNE takes one buffer; Tools/chatterbox_ref.py), and the tokenizer, into
# Content/Voice/Chatterbox beside the voices (in git). Taken from the local model folder (F:/ADP-Voice/chatterbox-onnx,
# made by step 1); without it the crew speak with Kokoro.
$C = Join-Path $D 'Chatterbox'
$S = 'F:\ADP-Voice\chatterbox-onnx'
New-Item -ItemType Directory -Force $C | Out-Null
foreach ($f in 'single\embed_tokens.onnx', 'single\language_model_q4.onnx', 'single\conditional_decoder.onnx', 'tokenizer.json') {
  $o = Join-Path $C (Split-Path $f -Leaf)
  if (-not (Test-Path $o)) {
    # language_model_q4_ue.onnx = the LM patched for Unreal's older ONNX Runtime (Tools/chatterbox_patch_gqa.py)
    $src = Join-Path $S ($f -replace 'language_model_q4\.onnx$', 'language_model_q4_ue.onnx')
    if (-not (Test-Path $src)) { $src = Join-Path $S $f }
    if (Test-Path $src) { Write-Host "Copying $f"; Copy-Item $src $o }
    else { Write-Warning "Chatterbox: $f isn't in $S - the crew will speak with Kokoro" }
  }
}
# the turbo decoder (ResembleAI/chatterbox-turbo-ONNX, MIT): distilled, ~5x faster, same machine-checked quality on this
# model's speech tokens; the game uses it by default (-ChatterboxDecoder=full picks the full one, which stays the fallback).
# Re-saved with its weights inside (onnx.save_model, no external data) as F:/ADP-Voice/chatterbox-turbo/single/.
$o = Join-Path $C 'conditional_decoder_turbo.onnx'
$src = 'F:\ADP-Voice\chatterbox-turbo\single\conditional_decoder_turbo.onnx'
if (-not (Test-Path $o)) {
  if (Test-Path $src) { Write-Host 'Copying conditional_decoder_turbo.onnx'; Copy-Item $src $o }
  else { Write-Warning "Chatterbox: $src isn't there - the full decoder is used" }
}
