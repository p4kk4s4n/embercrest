use crate::audio_mixer::SharedMixer;

/// Platform speaker output handle (`cpal` on desktop, WebAudio `ScriptProcessorNode` on `wasm32`).
pub struct AudioOutputHandle {
    #[cfg(not(target_arch = "wasm32"))]
    _stream: Option<cpal::Stream>,
    #[cfg(target_arch = "wasm32")]
    ctx: Option<web_sys::AudioContext>,
    #[cfg(target_arch = "wasm32")]
    _node: Option<web_sys::ScriptProcessorNode>,
    #[cfg(target_arch = "wasm32")]
    _callback: Option<wasm_bindgen::closure::Closure<dyn FnMut(web_sys::AudioProcessingEvent)>>,
}

impl AudioOutputHandle {
    #[cfg(not(target_arch = "wasm32"))]
    pub fn start(mixer: SharedMixer) -> Self {
        use cpal::traits::{DeviceTrait, HostTrait, StreamTrait};

        let stream = (|| -> Option<cpal::Stream> {
            let host = cpal::default_host();
            let device = host.default_output_device()?;
            let cfg = device.default_output_config().ok()?;
            let channels = cfg.channels() as usize;
            let sample_rate = cfg.sample_rate().0;
            let err_fn = |_err| {};
            let stream = match cfg.sample_format() {
                cpal::SampleFormat::F32 => device.build_output_stream(
                    &cfg.into(),
                    move |data: &mut [f32], _| {
                        mixer.mix_into_interleaved(data, channels, sample_rate);
                    },
                    err_fn,
                    None,
                ),
                cpal::SampleFormat::I16 => {
                    let mut tmp = Vec::new();
                    device.build_output_stream(
                        &cfg.into(),
                        move |data: &mut [i16], _| {
                            tmp.resize(data.len(), 0.0);
                            mixer.mix_into_interleaved(&mut tmp, channels, sample_rate);
                            for (dst, &src) in data.iter_mut().zip(tmp.iter()) {
                                *dst = (src * i16::MAX as f32) as i16;
                            }
                        },
                        err_fn,
                        None,
                    )
                }
                cpal::SampleFormat::U16 => {
                    let mut tmp = Vec::new();
                    device.build_output_stream(
                        &cfg.into(),
                        move |data: &mut [u16], _| {
                            tmp.resize(data.len(), 0.0);
                            mixer.mix_into_interleaved(&mut tmp, channels, sample_rate);
                            for (dst, &src) in data.iter_mut().zip(tmp.iter()) {
                                *dst = ((src * 0.5 + 0.5) * u16::MAX as f32) as u16;
                            }
                        },
                        err_fn,
                        None,
                    )
                }
                _ => return None,
            }
            .ok()?;
            stream.play().ok()?;
            Some(stream)
        })();

        Self { _stream: stream }
    }

    #[cfg(target_arch = "wasm32")]
    pub fn start(mixer: SharedMixer) -> Self {
        use wasm_bindgen::closure::Closure;
        use wasm_bindgen::JsCast;

        // Start suspended and silent until the user clicks/taps `unlock()`.
        let Ok(ctx) = web_sys::AudioContext::new() else {
            return Self {
                ctx: None,
                _node: None,
                _callback: None,
            };
        };
        let _ = ctx.suspend();
        let sample_rate = ctx.sample_rate() as u32;
        let Ok(node) = ctx.create_script_processor_with_buffer_size_and_number_of_input_channels_and_number_of_output_channels(1024, 0, 1) else {
            return Self {
                ctx: Some(ctx),
                _node: None,
                _callback: None,
            };
        };
        let mut mono_buf = vec![0.0f32; 1024];
        let cb = Closure::wrap(Box::new(move |ev: web_sys::AudioProcessingEvent| {
            if let Ok(out_buf) = ev.output_buffer() {
                let len = out_buf.length() as usize;
                mono_buf.resize(len, 0.0);
                if mixer.is_unlocked() {
                    mixer.mix_into_interleaved(&mut mono_buf, 1, sample_rate);
                } else {
                    mono_buf.fill(0.0);
                }
                let _ = out_buf.copy_to_channel(&mono_buf, 0);
            }
        }) as Box<dyn FnMut(web_sys::AudioProcessingEvent)>);
        node.set_onaudioprocess(Some(cb.as_ref().unchecked_ref()));
        let _ = node.connect_with_audio_node(&ctx.destination());

        Self {
            ctx: Some(ctx),
            _node: Some(node),
            _callback: Some(cb),
        }
    }

    pub fn unlock(&self) {
        #[cfg(target_arch = "wasm32")]
        if let Some(ctx) = &self.ctx {
            let _ = ctx.resume();
        }
    }
}
