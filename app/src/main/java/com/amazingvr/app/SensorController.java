package com.amazingvr.app;

import android.content.Context;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Build;
import android.view.Display;
import android.view.Surface;
import android.view.WindowManager;

/**
 * Collects rotation vector, gyroscope, accelerometer and linear acceleration streams
 * and forwards them to the native Vulkan renderer. The rotation matrix is remapped
 * into the current landscape screen coordinate frame so that the camera basis matches
 * what the viewer sees.
 */
public final class SensorController implements SensorEventListener {
    public interface Listener {
        void onSensors(float[] rot9, float[] gyro3, float[] accel3, float[] linear3);
    }

    private final SensorManager sensorManager;
    private final WindowManager windowManager;
    private final Listener listener;

    private Sensor rotationSensor;
    private Sensor gyroSensor;
    private Sensor accelSensor;
    private Sensor linearSensor;
    private boolean registered;

    private final float[] rotRaw = new float[9];
    private final float[] rotScreen = new float[9];
    private final float[] rotOut = new float[9];
    private final float[] gyro = new float[3];
    private final float[] accel = new float[3];
    private final float[] linear = new float[3];
    private long lastSendNanos = 0L;
    private int eventCount = 0;
    private boolean rotationSeen = false;

    public SensorController(Context context, Listener listener) {
        sensorManager = (SensorManager) context.getSystemService(Context.SENSOR_SERVICE);
        windowManager = (WindowManager) context.getSystemService(Context.WINDOW_SERVICE);
        this.listener = listener;
        rotationSensor = sensorManager.getDefaultSensor(Sensor.TYPE_ROTATION_VECTOR);
        if (rotationSensor == null) rotationSensor = sensorManager.getDefaultSensor(Sensor.TYPE_GAME_ROTATION_VECTOR);
        gyroSensor = sensorManager.getDefaultSensor(Sensor.TYPE_GYROSCOPE);
        accelSensor = sensorManager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        linearSensor = sensorManager.getDefaultSensor(Sensor.TYPE_LINEAR_ACCELERATION);
        // Fallback if TYPE_LINEAR_ACCELERATION is missing: derive from accelerometer in native.
        rotRaw[0] = rotRaw[4] = rotRaw[8] = 1.0f;
        rotScreen[0] = rotScreen[4] = rotScreen[8] = 1.0f;
        rotOut[0] = rotOut[4] = rotOut[8] = 1.0f;
    }

    public void start() {
        if (registered) return;
        int rate = SensorManager.SENSOR_DELAY_GAME;
        if (rotationSensor != null) sensorManager.registerListener(this, rotationSensor, rate);
        if (gyroSensor != null) sensorManager.registerListener(this, gyroSensor, rate);
        if (accelSensor != null) sensorManager.registerListener(this, accelSensor, rate);
        if (linearSensor != null) sensorManager.registerListener(this, linearSensor, rate);
        registered = true;
        eventCount = 0;
        rotationSeen = false;
        // No synthetic identity sample is pushed: the native camera waits for the first real
        // rotation-vector sample and aligns that orientation to the scene stage. This keeps the
        // startup view consistent across devices and emulator sensor states.
    }

    public void stop() {
        if (!registered) return;
        sensorManager.unregisterListener(this);
        registered = false;
    }

    public boolean hasRotationSensor() { return rotationSensor != null; }

    public String describeSensors() {
        StringBuilder sb = new StringBuilder();
        sb.append(rotationSensor != null ? "ROT+VEC" : "NO-ROT");
        sb.append(gyroSensor != null ? " · GYRO" : " · NO-GYRO");
        sb.append(accelSensor != null ? " · ACCEL" : "");
        sb.append(linearSensor != null ? " · LINEAR" : "");
        return sb.toString();
    }

    @SuppressWarnings("deprecation")
    private int displayRotation() {
        Display d = windowManager.getDefaultDisplay();
        return d != null ? d.getRotation() : Surface.ROTATION_0;
    }

    private void remapToScreen() {
        int axisX, axisY;
        switch (displayRotation()) {
            case Surface.ROTATION_90:
                axisX = SensorManager.AXIS_Y;
                axisY = SensorManager.AXIS_MINUS_X;
                break;
            case Surface.ROTATION_180:
                axisX = SensorManager.AXIS_MINUS_X;
                axisY = SensorManager.AXIS_MINUS_Y;
                break;
            case Surface.ROTATION_270:
                axisX = SensorManager.AXIS_MINUS_Y;
                axisY = SensorManager.AXIS_X;
                break;
            case Surface.ROTATION_0:
            default:
                axisX = SensorManager.AXIS_X;
                axisY = SensorManager.AXIS_Y;
                break;
        }
        if (SensorManager.remapCoordinateSystem(rotRaw, axisX, axisY, rotScreen)) {
            System.arraycopy(rotScreen, 0, rotOut, 0, 9);
        } else {
            System.arraycopy(rotRaw, 0, rotOut, 0, 9);
        }
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        switch (event.sensor.getType()) {
            case Sensor.TYPE_ROTATION_VECTOR:
            case Sensor.TYPE_GAME_ROTATION_VECTOR:
                SensorManager.getRotationMatrixFromVector(rotRaw, event.values);
                remapToScreen();
                rotationSeen = true;
                break;
            case Sensor.TYPE_GYROSCOPE:
                gyro[0] = event.values[0];
                gyro[1] = event.values[1];
                gyro[2] = event.values[2];
                break;
            case Sensor.TYPE_ACCELEROMETER:
                accel[0] = event.values[0];
                accel[1] = event.values[1];
                accel[2] = event.values[2];
                break;
            case Sensor.TYPE_LINEAR_ACCELERATION:
                linear[0] = event.values[0];
                linear[1] = event.values[1];
                linear[2] = event.values[2];
                break;
            default:
                break;
        }
        long now = System.nanoTime();
        eventCount++;
        // Only forward samples once a real orientation exists (or if the device has no
        // rotation-vector sensor at all, in which case the native side uses a neutral basis).
        boolean orientationReady = rotationSeen || rotationSensor == null;
        // Throttle JNI crossings to roughly 60 Hz while still delivering the freshest sample.
        if (orientationReady && (now - lastSendNanos >= 14_000_000L || eventCount < 6)) {
            lastSendNanos = now;
            listener.onSensors(rotOut, gyro, accel, linear);
        }
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        // No-op: rotation-vector fusion handles accuracy internally.
    }
}
