package org.robot.humanoid.ble;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.le.BluetoothLeScanner;
import android.bluetooth.le.ScanCallback;
import android.bluetooth.le.ScanFilter;
import android.bluetooth.le.ScanResult;
import android.bluetooth.le.ScanSettings;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelUuid;
import android.content.SharedPreferences;

import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.util.Collections;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.atomic.AtomicInteger;

/** Application BLE client for the existing Robot Chest simulation protocol. */
public final class RobotBleSdk {
    public static final UUID SERVICE_UUID =
            UUID.fromString("6f3a0001-7d91-4a6d-9a26-6ee820365cad");
    public static final UUID COMMAND_UUID =
            UUID.fromString("6f3a0002-7d91-4a6d-9a26-6ee820365cad");
    public static final UUID RESPONSE_UUID =
            UUID.fromString("6f3a0003-7d91-4a6d-9a26-6ee820365cad");

    public interface Listener {
        void onState(JSONObject state);
        void onError(String code, String message);
        default void onTrace(String direction, String data) {}
    }

    private final Context context;
    private final Handler handler;
    private final String token;
    private final Listener listener;
    private final AtomicInteger requestId;
    private BluetoothGatt gatt;
    private BluetoothGattCharacteristic command;
    private BluetoothGattCharacteristic response;
    private String session;
    private int sequence;
    private int generation;
    private Transaction pending;
    private Runnable timeout;
    private boolean connecting;
    private byte[] writeBytes;
    private int writeOffset;

    public RobotBleSdk(Context context, String token, Listener listener) {
        this.context = context.getApplicationContext();
        this.token = token;
        this.listener = listener;
        this.handler = new Handler(Looper.getMainLooper());
        SharedPreferences prefs = context.getSharedPreferences("robot_ble_sdk", Context.MODE_PRIVATE);
        int saved = prefs.getInt("request_id", 0);
        if (saved < 0) saved = 0;
        requestId = new AtomicInteger(saved);
        if (token == null || token.length() < 24) {
            throw new IllegalArgumentException("BLE access token must be at least 24 characters");
        }
    }

    public synchronized void connect() {
        if (pending != null || connecting) throwOnMain("busy", "A BLE request is already pending");
        BluetoothManager manager =
                (BluetoothManager) context.getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter adapter = manager == null ? null : manager.getAdapter();
        if (adapter == null || !adapter.isEnabled()) throwOnMain("bluetooth_unavailable", "Bluetooth is unavailable");
        BluetoothLeScanner scanner = adapter.getBluetoothLeScanner();
        if (scanner == null) throwOnMain("bluetooth_unavailable", "BLE scanner is unavailable");
        connecting = true;
        clearLink();

        // Scan broadly because some BlueZ BSPs expose the bonded device name
        // without repeating the custom 128-bit service UUID in every packet.
        ScanFilter filter = new ScanFilter.Builder().build();
        ScanSettings settings = new ScanSettings.Builder()
                .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
                .build();
        try {
            scanner.startScan(Collections.singletonList(filter), settings, scanCallback);
            timeout = () -> {
                scanner.stopScan(scanCallback);
                connecting = false;
                listener.onError("timeout", "BLE scan timed out");
            };
            handler.postDelayed(timeout, 5000);
        } catch (SecurityException error) {
            connecting = false;
            listener.onError("permission_required", "Bluetooth scan permission is required");
        }
    }

    public synchronized void connectDirect(String address) {
        if (pending != null || connecting) throwOnMain("busy", "A BLE request is already pending");
        BluetoothManager manager =
                (BluetoothManager) context.getSystemService(Context.BLUETOOTH_SERVICE);
        BluetoothAdapter adapter = manager == null ? null : manager.getAdapter();
        if (adapter == null || !adapter.isEnabled()) {
            throwOnMain("bluetooth_unavailable", "Bluetooth is unavailable");
        }
        final BluetoothDevice device;
        try {
            device = adapter.getRemoteDevice(address);
        } catch (IllegalArgumentException error) {
            throwOnMain("invalid_address", "Invalid RobotChest Bluetooth address");
            return;
        }
        connecting = true;
        clearLink();
        timeout = () -> {
            synchronized (RobotBleSdk.this) {
                connecting = false;
                listener.onError("timeout", "Direct BLE connection timed out");
            }
        };
        handler.postDelayed(timeout, 5000);
        try {
            gatt = device.connectGatt(context, false, gattCallback);
        } catch (SecurityException error) {
            connecting = false;
            listener.onError("permission_required", "Bluetooth connect permission is required");
        }
    }

    private final ScanCallback scanCallback = new ScanCallback() {
        @Override
        public void onScanResult(int callbackType, ScanResult result) {
            BluetoothDevice device = result.getDevice();
            String name = result.getScanRecord() == null ? null : result.getScanRecord().getDeviceName();
            boolean namedRobotChest = "RobotChest".equalsIgnoreCase(name)
                    || (device.getName() != null && device.getName().equalsIgnoreCase("RobotChest"));
            boolean advertisedService = result.getScanRecord() != null
                    && result.getScanRecord().getServiceUuids() != null
                    && result.getScanRecord().getServiceUuids().contains(new ParcelUuid(SERVICE_UUID));
            if (!namedRobotChest && !advertisedService) return;
            BluetoothLeScanner scanner = BluetoothAdapter.getDefaultAdapter().getBluetoothLeScanner();
            if (scanner != null) scanner.stopScan(this);
            if (timeout != null) handler.removeCallbacks(timeout);
            try {
                gatt = device.connectGatt(context, false, gattCallback);
            } catch (SecurityException error) {
                listener.onError("permission_required", "Bluetooth connect permission is required");
            }
        }

        @Override
        public void onScanFailed(int errorCode) {
            connecting = false;
            listener.onError("bluetooth_error", "BLE scan failed: " + errorCode);
        }
    };

    private final BluetoothGattCallback gattCallback = new BluetoothGattCallback() {
        @Override
        public void onConnectionStateChange(BluetoothGatt bluetoothGatt, int status, int newState) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                if (timeout != null) handler.removeCallbacks(timeout);
                timeout = null;
                try {
                    bluetoothGatt.discoverServices();
                } catch (SecurityException error) {
                    listener.onError("permission_required", "Bluetooth connect permission is required");
                }
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                clearLink();
                listener.onError("disconnected", "BLE disconnected");
            }
        }

        @Override
        public void onServicesDiscovered(BluetoothGatt bluetoothGatt, int status) {
            BluetoothGattService service = bluetoothGatt.getService(SERVICE_UUID);
            if (service == null) {
                disconnect();
                listener.onError("bluetooth_error", "Robot Chest BLE service not found");
                return;
            }
            command = service.getCharacteristic(COMMAND_UUID);
            response = service.getCharacteristic(RESPONSE_UUID);
            if (command == null || response == null) {
                disconnect();
                listener.onError("bluetooth_error", "Robot Chest BLE characteristics not found");
                return;
            }
            connecting = false;
            transaction("state", new JSONObject(), listener::onState);
        }

        @Override
        public void onCharacteristicWrite(BluetoothGatt bluetoothGatt,
                                          BluetoothGattCharacteristic characteristic,
                                          int status) {
            if (!characteristic.getUuid().equals(COMMAND_UUID)) return;
            if (status != BluetoothGatt.GATT_SUCCESS) {
                listener.onError("bluetooth_error", "BLE write failed: " + status);
                disconnect();
                return;
            }
            handler.postDelayed(() -> writeNextChunk(), 20);
        }

        @Override
        public void onCharacteristicRead(BluetoothGatt bluetoothGatt,
                                         BluetoothGattCharacteristic characteristic,
                                         byte[] value,
                                         int status) {
            if (characteristic.getUuid().equals(RESPONSE_UUID)) {
                RobotBleSdk.this.onCharacteristicReadResult(value, status);
            }
        }

        @Override
        @SuppressWarnings("deprecation")
        public void onCharacteristicRead(BluetoothGatt bluetoothGatt,
                                         BluetoothGattCharacteristic characteristic,
                                         int status) {
            if (characteristic.getUuid().equals(RESPONSE_UUID)) {
                RobotBleSdk.this.onCharacteristicReadResult(characteristic.getValue(), status);
            }
        }
    };

    public synchronized void claim() {
        transaction("claim", new JSONObject(), result -> {
            try {
                session = result.optString("session", "");
                if (session.isEmpty()) throw new Exception("Claim returned no session");
                sequence = 0;
            } catch (Exception error) {
                listener.onError("invalid_session", error.getMessage());
                return;
            }
            listener.onState(result);
        });
    }

    public synchronized void arm() {
        requireSession();
        JSONObject body = new JSONObject();
        try { body.put("session", session); } catch (Exception ignored) {}
        transaction("arm", body, listener::onState);
    }

    public synchronized void forward(double speed) { drive("forward", speed); }
    public synchronized void backward(double speed) { drive("reverse", speed); }
    public synchronized void left(double speed) { drive("left", speed); }
    public synchronized void right(double speed) { drive("right", speed); }

    public synchronized void drive(String direction, double speed) {
        requireSession();
        if (!direction.equals("forward") && !direction.equals("reverse")
                && !direction.equals("left") && !direction.equals("right")) {
            throwOnMain("invalid_command", "Invalid direction");
        }
        if (!Double.isFinite(speed) || speed < 0 || speed > 0.35) {
            throwOnMain("invalid_command", "Speed must be in 0..0.35 m/s");
        }
        JSONObject body = new JSONObject();
        try {
            body.put("session", session);
            body.put("seq", ++sequence);
            body.put("direction", direction);
            body.put("speed", speed);
        } catch (Exception error) {
            throwOnMain("sdk_error", error.getMessage());
        }
        transaction("command", body, listener::onState);
    }

    public synchronized void stop() {
        invalidate();
        transaction("stop", new JSONObject(), listener::onState);
    }

    public synchronized void estop() {
        invalidate();
        transaction("estop", new JSONObject(), listener::onState);
    }

    public synchronized void reset() {
        transaction("reset", new JSONObject(), result -> {
            invalidate();
            listener.onState(result);
        });
    }

    public synchronized void disconnect() {
        if (pending == null && gatt != null && command != null && response != null) {
            JSONObject body = new JSONObject();
            if (session != null && !session.isEmpty()) {
                try { body.put("session", session); } catch (Exception ignored) {}
            }
            try {
                if (session != null && !session.isEmpty()) {
                    transaction("release", body, result -> {
                        invalidate();
                        closeLink();
                        listener.onState(result);
                    });
                } else {
                    transaction("stop", new JSONObject(), result -> {
                        invalidate();
                        closeLink();
                        listener.onState(result);
                    });
                }
            } catch (Exception ignored) {
                invalidate();
                closeLink();
            }
            return;
        }
        invalidate();
        closeLink();
    }

    private void closeLink() {
        writeBytes = null;
        writeOffset = 0;
        if (gatt != null) {
            try {
                gatt.disconnect();
                gatt.close();
            } catch (SecurityException ignored) {}
        }
        gatt = null;
        command = null;
        response = null;
    }

    private static String toHex(byte[] bytes) {
        char[] hex = "0123456789abcdef".toCharArray();
        char[] out = new char[bytes.length * 2];
        for (int i = 0; i < bytes.length; i++) {
            int value = bytes[i] & 0xff;
            out[i * 2] = hex[value >>> 4];
            out[i * 2 + 1] = hex[value & 0xf];
        }
        return new String(out);
    }

    private void requireSession() {
        if (session == null || session.isEmpty()) {
            throwOnMain("no_session", "Claim and explicitly arm before driving");
        }
    }

    private synchronized void invalidate() {
        generation++;
        session = null;
        sequence = 0;
        if (pending != null) {
            disconnect();
        }
    }

    private synchronized void clearLink() {
        generation++;
        session = null;
        sequence = 0;
        pending = null;
        writeBytes = null;
        writeOffset = 0;
        if (timeout != null) handler.removeCallbacks(timeout);
    }

    private interface ResultListener {
        void onResult(JSONObject result);
    }

    private static final class Transaction {
        final int id;
        final int generation;
        final ResultListener listener;

        Transaction(int id, int generation, ResultListener listener) {
            this.id = id;
            this.generation = generation;
            this.listener = listener;
        }
    }

    private synchronized void transaction(String op, JSONObject body, ResultListener resultListener) {
        if (gatt == null || command == null || response == null) {
            throwOnMain("disconnected", "Connect BLE before sending requests");
        }
        if (pending != null) throwOnMain("busy", "A BLE operation is pending");

        int id = requestId.incrementAndGet();
        SharedPreferences prefs = context.getSharedPreferences("robot_ble_sdk", Context.MODE_PRIVATE);
        prefs.edit().putInt("request_id", id).apply();
        JSONObject frame = new JSONObject();
        try {
            frame.put("id", id);
            frame.put("op", op);
            frame.put("body", body);
            frame.put("auth", token);
        } catch (Exception error) {
            throwOnMain("sdk_error", error.getMessage());
        }

        byte[] bytes = (frame.toString() + "\n").getBytes(StandardCharsets.UTF_8);
        if (bytes.length > 512) throwOnMain("request_too_large", "BLE request exceeds 512 bytes");
        listener.onTrace("TX", frame.toString());

        int txGeneration = generation;
        pending = new Transaction(id, txGeneration, resultListener);
        writeBytes = bytes;
        writeOffset = 0;
        writeNextChunk();

        timeout = () -> {
            synchronized (RobotBleSdk.this) {
                if (pending != null && pending.id == id) {
                    disconnect();
                    listener.onError("timeout", "BLE request timed out; link disconnected");
                }
            }
        };
        handler.postDelayed(timeout, 1000);
    }

    private void writeChunks(byte[] bytes, int offset) {
        writeBytes = bytes;
        writeOffset = offset;
        writeNextChunk();
    }

    private void writeNextChunk() {
        if (writeBytes == null) return;
        if (writeOffset >= writeBytes.length) {
            writeBytes = null;
            writeOffset = 0;
            readResponse();
            return;
        }
        int end = Math.min(writeBytes.length, writeOffset + 20);
        byte[] chunk = new byte[end - writeOffset];
        System.arraycopy(writeBytes, writeOffset, chunk, 0, chunk.length);
        try {
            listener.onTrace("TX_CHUNK", "offset=" + writeOffset
                    + " length=" + chunk.length
                    + " hex=" + toHex(chunk)
                    + " text=" + new String(chunk, StandardCharsets.UTF_8));
            command.setValue(chunk);
            command.setWriteType(BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT);
            gatt.writeCharacteristic(command);
            writeOffset = end;
        } catch (SecurityException error) {
            listener.onError("permission_required", "Bluetooth write permission is required");
        }
    }

    private void readResponse() {
        try {
            gatt.readCharacteristic(response);
        } catch (SecurityException error) {
            listener.onError("permission_required", "Bluetooth read permission is required");
        }
    }

    private void onCharacteristicReadResult(byte[] value, int status) {
        Transaction tx;
        synchronized (this) {
            tx = pending;
            if (tx == null) return;
            if (timeout != null) handler.removeCallbacks(timeout);
            pending = null;
        }
        try {
            listener.onTrace("RX", new String(value, StandardCharsets.UTF_8));
            JSONObject reply = new JSONObject(new String(value, StandardCharsets.UTF_8));
            if (!reply.optBoolean("ok", false)) {
                listener.onError("request_rejected", reply.optString("error", "Request rejected"));
                return;
            }
            if (reply.optInt("id", -1) != tx.id) {
                handler.postDelayed(() -> readResponse(), 20);
                synchronized (this) { pending = tx; }
                return;
            }
            tx.listener.onResult(reply.optJSONObject("result"));
        } catch (Exception error) {
            listener.onError("invalid_response", "Malformed BLE response");
        }
    }

    private void throwOnMain(String code, String message) {
        listener.onError(code, message);
        throw new IllegalStateException(message);
    }
}
