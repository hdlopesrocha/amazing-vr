package com.amazingvr.app;

import android.content.Context;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaPlayer;
import android.media.MediaRecorder;
import android.media.audiofx.Visualizer;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.Log;

/**
 * Live audio input for the renderer: microphone capture (AudioRecord + in-app FFT) or a
 * picked music file (MediaPlayer + Android Visualizer FFT/waveform). Emits five normalised
 * values {level, bass, mid, treble, beat} to the native Vulkan renderer at capture rate.
 */
public final class AudioAnalyzer {
    private static final String TAG = "AmazingAudio";
    public static final int MODE_OFF = 0;
    public static final int MODE_MIC = 1;
    public static final int MODE_FILE = 2;

    public interface StatusListener {
        void onAudioStatus(int mode, String detail);
    }

    private static final int MIC_RATE = 44100;
    private static final int MIC_FFT_N = 1024;

    private final Context context;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private StatusListener statusListener;

    private int mode = MODE_OFF;
    private String detail = "synthetic clock";

    private volatile boolean micRunning;
    private Thread micThread;
    private AudioRecord micRecord;

    private MediaPlayer player;
    private Visualizer visualizer;
    private int visualizerCaptureSize = 1024;

    // Visualizer callback state (FFT + waveform callbacks both arrive on the main looper).
    private volatile float fftBassTarget, fftMidTarget, fftTrebleTarget;
    private float smLevel, smBass, smMid, smTreble;

    public AudioAnalyzer(Context context) {
        this.context = context.getApplicationContext();
    }

    public void setStatusListener(StatusListener listener) {
        statusListener = listener;
    }

    public int getMode() { return mode; }
    public String getDetail() { return detail; }

    public String modeLabel() {
        switch (mode) {
            case MODE_MIC: return "MIC";
            case MODE_FILE: return "FILE";
            default: return "SYNTH";
        }
    }

    public void stop() {
        stopInternal();
        mode = MODE_OFF;
        detail = "synthetic clock";
        pushAudio(0f, 0f, 0f, 0f, 0f);
        notifyStatus();
    }

    public void release() {
        stopInternal();
    }

    /** Start microphone capture. Caller must already hold RECORD_AUDIO permission. */
    public boolean startMic() {
        stopInternal();
        mode = MODE_MIC;
        detail = "requesting microphone";
        try {
            int minBuf = AudioRecord.getMinBufferSize(MIC_RATE, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT);
            if (minBuf <= 0) minBuf = MIC_FFT_N * 4;
            int source = MediaRecorder.AudioSource.VOICE_RECOGNITION;
            AudioRecord candidate = null;
            try {
                candidate = new AudioRecord(source, MIC_RATE, AudioFormat.CHANNEL_IN_MONO,
                        AudioFormat.ENCODING_PCM_16BIT, Math.max(minBuf, MIC_FFT_N * 8));
                if (candidate.getState() != AudioRecord.STATE_INITIALIZED) {
                    candidate.release();
                    candidate = null;
                }
            } catch (Throwable ignored) { }
            if (candidate == null) {
                candidate = new AudioRecord(MediaRecorder.AudioSource.MIC, MIC_RATE,
                        AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT,
                        Math.max(minBuf, MIC_FFT_N * 8));
            }
            if (candidate.getState() != AudioRecord.STATE_INITIALIZED) {
                candidate.release();
                mode = MODE_OFF;
                detail = "microphone unavailable";
                notifyStatus();
                return false;
            }
            micRecord = candidate;
            micRunning = true;
            detail = "listening";
            micRecord.startRecording();
            micThread = new Thread(this::micLoop, "AmazingMic");
            micThread.start();
            notifyStatus();
            Log.i(TAG, "microphone capture started");
            return true;
        } catch (Throwable t) {
            Log.w(TAG, "startMic failed", t);
            releaseMic();
            mode = MODE_OFF;
            detail = "microphone error";
            notifyStatus();
            return false;
        }
    }

    /** Play a picked audio file via MediaPlayer and analyse it with Visualizer. */
    public boolean playFile(Uri uri, String displayName) {
        stopInternal();
        mode = MODE_FILE;
        detail = displayName != null && !displayName.isEmpty() ? displayName : "picked music";
        try {
            MediaPlayer mp = new MediaPlayer();
            mp.setAudioAttributes(new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build());
            mp.setDataSource(context, uri);
            mp.setLooping(true);
            mp.setOnErrorListener((m, what, extra) -> {
                Log.w(TAG, "MediaPlayer error " + what + "/" + extra);
                stop();
                return true;
            });
            mp.prepare();
            mp.start();
            player = mp;
            attachVisualizer(mp.getAudioSessionId());
            notifyStatus();
            Log.i(TAG, "playing picked audio: " + detail);
            return true;
        } catch (Throwable t) {
            Log.w(TAG, "playFile failed", t);
            stopInternal();
            mode = MODE_OFF;
            detail = "could not play file";
            notifyStatus();
            return false;
        }
    }

    private void attachVisualizer(int sessionId) {
        try {
            int[] sizes = Visualizer.getCaptureSizeRange();
            int cap = 1024;
            if (sizes != null && sizes.length >= 2) {
                cap = Math.max(sizes[0], Math.min(sizes[1], cap));
            }
            // Capture size must be a power of two.
            cap = Integer.highestOneBit(Math.max(128, cap));
            visualizerCaptureSize = cap;
            Visualizer vis = new Visualizer(sessionId);
            vis.setCaptureSize(cap);
            try { vis.setScalingMode(Visualizer.SCALING_MODE_NORMALIZED); } catch (Throwable ignored) { }
            vis.setDataCaptureListener(new Visualizer.OnDataCaptureListener() {
                @Override public void onWaveFormDataCapture(Visualizer visualizer, byte[] waveform, int samplingRate) {
                    if (waveform == null || waveform.length == 0) return;
                    double sum = 0.0;
                    for (byte value : waveform) {
                        int d = (value & 0xFF) - 128;
                        sum += (double) d * d;
                    }
                    float rms = (float) Math.sqrt(sum / waveform.length) / 128f;
                    float levelTarget = clamp01((float) Math.pow(Math.min(1f, rms * 4.2f), 0.8f));
                    emitVisualizerFrame(levelTarget);
                }

                @Override public void onFftDataCapture(Visualizer visualizer, byte[] fft, int samplingRate) {
                    if (fft == null || fft.length < 8) return;
                    analyseVisualizerFft(fft, samplingRate);
                }
            }, Visualizer.getMaxCaptureRate(), true, true);
            vis.setEnabled(true);
            visualizer = vis;
        } catch (Throwable t) {
            Log.w(TAG, "Visualizer unavailable; playing without FFT", t);
            detail = detail + " (visualiser unavailable)";
        }
    }

    /**
     * Android Visualizer returns captureSize interleaved real/imag bytes (re0, im0, re1, im1...)
     * for bins 0..captureSize/2-1; frequency(k) = k * samplingRate / captureSize.
     */
    private void analyseVisualizerFft(byte[] fft, int samplingRate) {
        boolean interleaved = fft.length >= visualizerCaptureSize;
        int bins = interleaved ? fft.length / 2 : fft.length;
        // Visualizer reports sampling rate in milliHertz on Android; tolerate Hz too.
        int srHz = samplingRate;
        if (srHz <= 0) srHz = 44100;
        if (srHz > 192000) srHz = Math.round(srHz / 1000f);
        double bassSq = 0, midSq = 0, trebleSq = 0;
        int bassN = 0, midN = 0, trebleN = 0;
        for (int k = 1; k < bins; k++) {
            float mag;
            float freq;
            if (interleaved) {
                int re = fft[2 * k];
                int im = fft[2 * k + 1];
                mag = (float) Math.sqrt(re * re + im * im) / 128f;
                freq = k * srHz / (float) fft.length;
            } else {
                mag = (fft[k] & 0xFF) / 255f;
                freq = k * (srHz * 0.5f) / (float) (bins - 1);
            }
            double p = (double) mag * mag;
            if (freq >= 28f && freq < 180f) { bassSq += p; bassN++; }
            else if (freq >= 180f && freq < 1800f) { midSq += p; midN++; }
            else if (freq >= 1800f && freq < 9000f) { trebleSq += p; trebleN++; }
        }
        fftBassTarget = bandNorm(bassSq, bassN, 3.2f);
        fftMidTarget = bandNorm(midSq, midN, 2.8f);
        fftTrebleTarget = bandNorm(trebleSq, trebleN, 3.4f);
    }

    private static float bandNorm(double sq, int count, float gain) {
        if (count <= 0) return 0f;
        float avg = (float) Math.sqrt(sq / count);
        return clamp01((float) Math.pow(Math.min(1f, avg * gain), 0.65f));
    }

    private long lastBeatNs = 0L;
    private float prevBassTarget = 0f;
    private float avgBass = 0f;
    private float beatEnv = 0f;

    private void emitVisualizerFrame(float levelTarget) {
        // Fast attack, slower release smoothing so the visuals stay fluid at ~20 Hz capture.
        smLevel = smooth(smLevel, levelTarget, 0.55f, 0.10f);
        float b = fftBassTarget, m = fftMidTarget, tr = fftTrebleTarget;
        smBass = smooth(smBass, b, 0.55f, 0.10f);
        smMid = smooth(smMid, m, 0.55f, 0.10f);
        smTreble = smooth(smTreble, tr, 0.55f, 0.10f);
        long now = System.nanoTime();
        avgBass = avgBass * 0.94f + b * 0.06f;
        float flux = b - prevBassTarget;
        if (flux > 0.045f && b > Math.max(0.12f, avgBass * 1.12f) && now - lastBeatNs > 170_000_000L) {
            beatEnv = 1f;
            lastBeatNs = now;
        } else {
            beatEnv *= 0.78f;
        }
        prevBassTarget = b;
        pushAudio(smLevel, smBass, smMid, smTreble, beatEnv);
    }

    private static float smooth(float current, float target, float attack, float release) {
        float k = target > current ? attack : release;
        return current + (target - current) * k;
    }

    // ------------------------------------------------------------------ microphone
    private void micLoop() {
        Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO);
        short[] buf = new short[MIC_FFT_N];
        float[] window = new float[MIC_FFT_N];
        for (int i = 0; i < MIC_FFT_N; i++) {
            window[i] = (float) (0.5 - 0.5 * Math.cos(2.0 * Math.PI * i / (MIC_FFT_N - 1)));
        }
        float[] re = new float[MIC_FFT_N];
        float[] im = new float[MIC_FFT_N];
        float level = 0f, bass = 0f, mid = 0f, treble = 0f, beat = 0f;
        float prevBass = 0f, avgB = 0f;
        long lastBeat = 0L;
        AudioRecord rec = micRecord;
        while (micRunning && rec != null) {
            int read;
            try {
                read = rec.read(buf, 0, MIC_FFT_N);
            } catch (Throwable t) {
                Log.w(TAG, "AudioRecord read failed", t);
                break;
            }
            if (read <= 0) {
                if (read == AudioRecord.ERROR_INVALID_OPERATION || read == AudioRecord.ERROR_BAD_VALUE) break;
                continue;
            }
            double sum = 0.0;
            for (int i = 0; i < MIC_FFT_N; i++) {
                float x = i < read ? buf[i] / 32768f : 0f;
                sum += x * x;
                re[i] = x * window[i];
                im[i] = 0f;
            }
            float rms = (float) Math.sqrt(sum / Math.max(1, read));
            fft(re, im);
            double bSq = 0, mSq = 0, tSq = 0;
            int bN = 0, mN = 0, tN = 0;
            for (int k = 1; k < MIC_FFT_N / 2; k++) {
                float freq = k * MIC_RATE / (float) MIC_FFT_N;
                double mag = Math.sqrt((double) re[k] * re[k] + (double) im[k] * im[k]) * 4.0 / MIC_FFT_N;
                double p = mag * mag;
                if (freq >= 28f && freq < 180f) { bSq += p; bN++; }
                else if (freq >= 180f && freq < 1800f) { mSq += p; mN++; }
                else if (freq >= 1800f && freq < 9000f) { tSq += p; tN++; }
            }
            float levelTarget = clamp01((float) Math.pow(Math.min(1f, rms * 3.6f), 0.8f));
            float bTarget = bandNorm(bSq, bN, 4.0f);
            float mTarget = bandNorm(mSq, mN, 4.0f);
            float tTarget = bandNorm(tSq, tN, 4.5f);
            level = smooth(level, levelTarget, 0.60f, 0.12f);
            bass = smooth(bass, bTarget, 0.65f, 0.11f);
            mid = smooth(mid, mTarget, 0.60f, 0.11f);
            treble = smooth(treble, tTarget, 0.60f, 0.11f);
            long now = System.nanoTime();
            avgB = avgB * 0.94f + bTarget * 0.06f;
            float flux = bTarget - prevBass;
            if (flux > 0.05f && bTarget > Math.max(0.12f, avgB * 1.12f) && now - lastBeat > 170_000_000L) {
                beat = 1f;
                lastBeat = now;
            } else {
                beat *= 0.78f;
            }
            prevBass = bTarget;
            pushAudio(level, bass, mid, treble, beat);
        }
    }

    private static void fft(float[] re, float[] im) {
        int n = re.length;
        int j = 0;
        for (int i = 1; i < n; i++) {
            int bit = n >> 1;
            for (; (j & bit) != 0; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) {
                float tr = re[i]; re[i] = re[j]; re[j] = tr;
                float ti = im[i]; im[i] = im[j]; im[j] = ti;
            }
        }
        for (int len = 2; len <= n; len <<= 1) {
            double ang = -2.0 * Math.PI / len;
            float wlenR = (float) Math.cos(ang), wlenI = (float) Math.sin(ang);
            for (int i = 0; i < n; i += len) {
                float wr = 1f, wi = 0f;
                int half = len >> 1;
                for (int k = 0; k < half; k++) {
                    int u = i + k, v = u + half;
                    float vr = re[v] * wr - im[v] * wi;
                    float vi = re[v] * wi + im[v] * wr;
                    re[v] = re[u] - vr;
                    im[v] = im[u] - vi;
                    re[u] += vr;
                    im[u] += vi;
                    float nwr = wr * wlenR - wi * wlenI;
                    wi = wr * wlenI + wi * wlenR;
                    wr = nwr;
                }
            }
        }
    }

    private static float clamp01(float v) {
        return v < 0f ? 0f : (v > 1f ? 1f : v);
    }

    private void pushAudio(float level, float bass, float mid, float treble, float beat) {
        float[] values = new float[]{
                clamp01(level), clamp01(bass), clamp01(mid), clamp01(treble), clamp01(beat)
        };
        NativeBridge.setAudio(values);
    }

    private void stopInternal() {
        micRunning = false;
        AudioRecord rec = micRecord;
        micRecord = null;
        if (rec != null) {
            try { rec.stop(); } catch (Throwable ignored) { }
            try { rec.release(); } catch (Throwable ignored) { }
        }
        Thread t = micThread;
        micThread = null;
        if (t != null) {
            try { t.join(350); } catch (InterruptedException ignored) { Thread.currentThread().interrupt(); }
        }
        Visualizer vis = visualizer;
        visualizer = null;
        if (vis != null) {
            try { vis.setEnabled(false); } catch (Throwable ignored) { }
            try { vis.release(); } catch (Throwable ignored) { }
        }
        MediaPlayer mp = player;
        player = null;
        if (mp != null) {
            try { mp.stop(); } catch (Throwable ignored) { }
            try { mp.release(); } catch (Throwable ignored) { }
        }
        smLevel = smBass = smMid = smTreble = 0f;
        fftBassTarget = fftMidTarget = fftTrebleTarget = 0f;
        prevBassTarget = 0f; avgBass = 0f; beatEnv = 0f;
    }

    private void releaseMic() {
        micRunning = false;
        if (micRecord != null) {
            try { micRecord.release(); } catch (Throwable ignored) { }
            micRecord = null;
        }
    }

    private void notifyStatus() {
        final int m = mode;
        final String d = detail;
        mainHandler.post(() -> {
            if (statusListener != null) statusListener.onAudioStatus(m, d);
        });
    }
}
