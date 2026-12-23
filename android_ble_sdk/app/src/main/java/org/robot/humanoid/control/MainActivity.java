package org.robot.humanoid.control;

import android.Manifest;
import android.app.Activity;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.json.JSONObject;
import org.robot.humanoid.ble.RobotBleSdk;

import java.util.ArrayList;

public class MainActivity extends Activity implements RobotBleSdk.Listener {
    private RobotBleSdk sdk;
    private EditText token;
    private TextView status;
    private TextView trace;
    private TextView protocolDetails;
    private boolean detailsVisible;
    private boolean connected;
    private final Handler holdHandler = new Handler(Looper.getMainLooper());
    private Runnable holdRunnable;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        requestPermissionsIfNeeded();

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(20), dp(20), dp(20), dp(20));

        status = new TextView(this);
        status.setTextSize(16f);
        status.setText("Enter the private Robot Chest token");
        root.addView(status);

        trace = new TextView(this);
        trace.setTextSize(11f);
        trace.setText("Activity log:\n");
        trace.setTextIsSelectable(true);
        root.addView(trace);

        protocolDetails = new TextView(this);
        protocolDetails.setTextSize(10f);
        protocolDetails.setTypeface(android.graphics.Typeface.MONOSPACE);
        protocolDetails.setText("Protocol details:\n");
        protocolDetails.setTextIsSelectable(true);
        protocolDetails.setVisibility(View.GONE);
        root.addView(protocolDetails);

        LinearLayout logButtons = new LinearLayout(this);
        logButtons.setOrientation(LinearLayout.HORIZONTAL);
        logButtons.addView(button("Show Protocol Details", v -> toggleProtocolDetails()));
        logButtons.addView(button("Clear Log", v -> clearLogs()));
        root.addView(logButtons);

        token = new EditText(this);
        token.setHint("BLE access token (24+ characters)");
        token.setText("RobotChestTemporaryToken2026A1");
        root.addView(token);

        root.addView(button("Connect / Scan", v -> createSdkAndConnect()));
        root.addView(button("Claim", v -> run(() -> sdk.claim())));
        root.addView(button("Arm", v -> run(() -> sdk.arm())));

        LinearLayout directions = new LinearLayout(this);
        directions.setOrientation(LinearLayout.HORIZONTAL);
        directions.setGravity(Gravity.CENTER);
        directions.addView(directionButton("Left", "left"));
        directions.addView(directionButton("Forward", "forward"));
        directions.addView(directionButton("Right", "right"));
        root.addView(directions);
        root.addView(directionButton("Backward", "backward"));
        root.addView(button("STOP", v -> run(() -> sdk.stop())));

        LinearLayout bottom = new LinearLayout(this);
        bottom.setOrientation(LinearLayout.HORIZONTAL);
        bottom.addView(button("Reset", v -> {
            clearLogs();
            appendLog("ACTION", "Reset controller");
            run(() -> sdk.reset());
        }));
        bottom.addView(button("Disconnect", v -> {
            appendLog("ACTION", "Disconnecting BLE and stopping motion");
            run(() -> sdk.disconnect());
        }));
        root.addView(bottom);

        ScrollView scroll = new ScrollView(this);
        scroll.addView(root);
        setContentView(scroll);
    }

    private void requestPermissionsIfNeeded() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.M) return;
        ArrayList<String> permissions = new ArrayList<>();
        permissions.add(Manifest.permission.BLUETOOTH_CONNECT);
        permissions.add(Manifest.permission.BLUETOOTH_SCAN);
        if (Build.VERSION.SDK_INT <= Build.VERSION_CODES.R) {
            permissions.add(Manifest.permission.ACCESS_FINE_LOCATION);
        }
        ArrayList<String> missing = new ArrayList<>();
        for (String permission : permissions) {
            if (checkSelfPermission(permission) != PackageManager.PERMISSION_GRANTED) {
                missing.add(permission);
            }
        }
        if (!missing.isEmpty()) {
            requestPermissions(missing.toArray(new String[0]), 1001);
        }
    }

    private void createSdkAndConnect() {
        String value = token.getText().toString();
        if (value.length() < 24) {
            status.setText("Token must be at least 24 characters");
            return;
        }
        try {
            sdk = new RobotBleSdk(this, value, this);
            status.setText("Connecting directly to RobotChest...");
            sdk.connectDirect("EC:3A:56:34:C2:FB");
        } catch (Exception error) {
            status.setText(error.getMessage());
        }
    }

    private void run(Runnable action) {
        if (sdk == null) {
            status.setText("Connect first");
            return;
        }
        try {
            action.run();
        } catch (Exception error) {
            status.setText(error.getMessage());
        }
    }

    private Button directionButton(String label, String direction) {
        Button button = new Button(this);
        button.setText(label);
        button.setOnTouchListener((view, event) -> {
            if (sdk == null) return true;
            if (event.getAction() == MotionEvent.ACTION_DOWN) {
                sendDirection(direction);
                holdRunnable = new Runnable() {
                    @Override
                    public void run() {
                        sendDirection(direction);
                        holdHandler.postDelayed(this, 100);
                    }
                };
                holdHandler.postDelayed(holdRunnable, 100);
            } else if (event.getAction() == MotionEvent.ACTION_UP
                    || event.getAction() == MotionEvent.ACTION_CANCEL) {
                holdHandler.removeCallbacks(holdRunnable);
                holdRunnable = null;
                try { sdk.stop(); } catch (Exception error) { status.setText(error.getMessage()); }
            }
            return true;
        });
        return button;
    }

    private void sendDirection(String direction) {
        try {
            if ("forward".equals(direction)) sdk.forward(0.20);
            else if ("backward".equals(direction)) sdk.backward(0.20);
            else if ("left".equals(direction)) sdk.left(0.10);
            else if ("right".equals(direction)) sdk.right(0.10);
        } catch (Exception error) {
            status.setText(error.getMessage());
        }
    }

    private Button button(String label, View.OnClickListener listener) {
        Button button = new Button(this);
        button.setText(label);
        button.setOnClickListener(listener);
        return button;
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    @Override
    public void onState(JSONObject state) {
        runOnUiThread(() -> status.setText(formatState(state)));
    }

    @Override
    public void onError(String code, String message) {
        runOnUiThread(() -> {
            status.setText(code + ": " + message);
            appendLog("ERROR", code + " - " + message);
        });
    }

    @Override
    public void onTrace(String direction, String data) {
        runOnUiThread(() -> {
            try {
                if (direction.startsWith("TX") || "RX".equals(direction)) {
                    JSONObject raw = new JSONObject(data);
                    appendProtocol(direction, raw.toString(2));
                }
                JSONObject frame = new JSONObject(data);
                String op = frame.optString("op", "");
                if ("TX".equals(direction)) {
                    appendLog("SENT", describeOperation(op));
                } else if ("RX".equals(direction) && frame.has("ok")) {
                    appendLog(frame.optBoolean("ok", false) ? "OK" : "REJECTED",
                            describeReply(frame));
                }
            } catch (Exception error) {
                appendLog(direction, data);
                appendProtocol(direction, data);
            }
        });
    }

    private void appendProtocol(String direction, String data) {
        if (data.length() > 10000) data = data.substring(0, 10000) + "\n...";
        String current = protocolDetails.getText().toString();
        if (current.length() > 16000) current = "Protocol details:\n";
        protocolDetails.setText(current + direction + "\n" + data + "\n");
    }

    private void toggleProtocolDetails() {
        detailsVisible = !detailsVisible;
        protocolDetails.setVisibility(detailsVisible ? View.VISIBLE : View.GONE);
    }

    private void clearLogs() {
        trace.setText("Activity log:\n");
        protocolDetails.setText("Protocol details:\n");
    }

    private String formatState(JSONObject state) {
        if (state == null) return "No board state";
        boolean armed = state.optBoolean("armed", false);
        boolean estop = state.optBoolean("estop", false);
        boolean inhibited = state.optBoolean("inhibited", true);
        String reason = state.optString("reason", "");
        String mode = state.optString("mode", "unknown");
        StringBuilder text = new StringBuilder();
        text.append("Mode: ").append(mode)
                .append("\nArm: ").append(armed ? "ARMED" : "DISARMED")
                .append("  |  Motion: ").append(inhibited ? "INHIBITED" : "ACTIVE");
        if (estop) text.append("\nEmergency stop: ACTIVE");
        if (!reason.isEmpty()) text.append("\nReason: ").append(reason);
        text.append("\nPhysical outputs: ")
                .append(state.optBoolean("physicalOutputEnabled", false) ? "ENABLED" : "DISABLED");
        return text.toString();
    }

    private String describeOperation(String op) {
        switch (op) {
            case "state": return "Read board status";
            case "claim": return "Request control claim";
            case "arm": return "Arm simulation control";
            case "stop": return "Stop motion and clear claim";
            case "reset": return "Reset controller, keep motion disarmed";
            case "release": return "Release control claim";
            case "estop": return "Emergency inhibit";
            case "command": return "Send direction command";
            default: return op.isEmpty() ? "BLE request" : op;
        }
    }

    private String describeReply(JSONObject frame) {
        if (frame.optBoolean("ok", false)) {
            JSONObject result = frame.optJSONObject("result");
            if (result != null) {
                if (result.has("session")) return "Control claim created";
                if (result.has("state")) result = result.optJSONObject("state");
                if (result != null) {
                    if (result.optString("reason", "").length() > 0) {
                        return result.optString("reason");
                    }
                    return result.optBoolean("armed", false) ? "Board is armed" : "Board is disarmed";
                }
            }
            return "Request accepted";
        }
        return frame.optString("error", "Request rejected");
    }

    private void appendLog(String label, String message) {
        String current = trace.getText().toString();
        if (current.length() > 4000) current = "Activity log:\n";
        trace.setText(current + label + ": " + message + "\n");
    }

    @Override
    protected void onPause() {
        holdHandler.removeCallbacks(holdRunnable);
        holdRunnable = null;
        super.onPause();
    }
}
