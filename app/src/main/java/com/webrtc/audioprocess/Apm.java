package com.webrtc.audioprocessing;

import android.content.Context;
import android.util.Log;

import com.zfdang.touchhelper.core.voice.config.AudioConfig;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;
import java.util.Iterator;
import java.util.Objects;
import java.util.concurrent.ConcurrentLinkedDeque;
import java.util.concurrent.LinkedBlockingDeque;

public class Apm {

    private final String TAG = "AudioProcessingManager";

    static {
        System.loadLibrary("audio_processing");
    }

    private long objData;
    private boolean isInit = false;
    private boolean isRecording = false;

    private static final double POWER_THRESHOLD = 100; // 信号功率门限（可根据设备校准）

//    private PcmFileWriter remoteWriter;

    private ArrayList<Double> erleList = new ArrayList<>();

    private final int samplesPer10ms = AudioConfig.SAMPLE_RATE * 10 / 1000;

    private static Apm instance;

    public static Apm getInstance() {
        if (instance == null) {
            try {
                instance = new Apm(true, 3);
            } catch (Exception e) {
                e.printStackTrace();
            }
        }
        return instance;
    }

    private Apm(boolean aec3Enable, int nsLevel) throws Exception {
        if(!nativeCreateApmInstance(aec3Enable, nsLevel)){
            throw new Exception("create apm failed!");
        }
        isInit = true;
    }

    public void initRemoteWriter(Context context) {
//        remoteWriter = new PcmFileWriter();
//        remoteWriter.initPcmFile(context, "remote");
    }

    public void close() {
        if(isInit){
            nativeFreeApmInstance();
            isInit = false;
        }
    }

    public int setStreamDelay(int delay){ return set_stream_delay_ms(delay);  }

    @Override
    protected void finalize() throws Throwable {
        super.finalize();
        close();
    }

    public void setRecording(boolean recording) {
        isRecording = recording;
    }

    public byte[] processCaptureStreamSamplesPer10ms(byte[] rawMicData) {
        short[] allMicData = new short[rawMicData.length / 2];
        try {
            ByteBuffer.wrap(rawMicData)
                    .order(ByteOrder.LITTLE_ENDIAN)
                    .asShortBuffer()
                    .get(allMicData);
        } catch (Exception e) {
            e.printStackTrace();
            return rawMicData;
        }
        short[] outputBuffer = new short[AudioConfig.OUTPUT_BUFFER_SIZE / 2];
        processStream(allMicData, outputBuffer);
        return shortToByteArray(outputBuffer);
    }

    public byte[] processCaptureStream(byte[] rawMicData) { // 16K, 16bits, mono， 10ms
        isRecording = true;
        short[] allMicData = new short[rawMicData.length / 2];
        try {
            ByteBuffer.wrap(rawMicData)
                    .order(ByteOrder.LITTLE_ENDIAN)
                    .asShortBuffer()
                    .get(allMicData);
        } catch (Exception e) {
            e.printStackTrace();
            return rawMicData;
        }

        double power = calculateAudioPower(allMicData);
        if (power < 100) {
            Log.d(TAG, "processCaptureStream power=" + power);
            return rawMicData;
        }

        short[] frameBuffer = new short[samplesPer10ms];
        short[] outputBuffer = new short[allMicData.length];

        // 步骤2：拆分超长数据为 10ms 小帧，逐帧处理
        int totalSamples = allMicData.length;
        int offset = 0;
        // 处理完整 10ms 帧
        while (offset + samplesPer10ms <= totalSamples) {
            System.arraycopy(allMicData, offset, frameBuffer, 0, samplesPer10ms);
            // 调用 JNI 处理单帧麦克风数据
            int ret = processingRender();
            if (ret == 0) {
                short[] out = new short[samplesPer10ms];
                processStream(frameBuffer, out);
                double erle = calculateERLE(frameBuffer, out);
                processErle(erle);
                System.arraycopy(out, 0, outputBuffer, offset, samplesPer10ms);
            } else {
                System.arraycopy(frameBuffer, 0, outputBuffer, offset, samplesPer10ms);
            }
            offset += samplesPer10ms;
        }

        // 步骤3：处理剩余不足 10ms 的数据（补 0）
        if (offset < totalSamples) {
            Arrays.fill(frameBuffer, (short) 0);
            int remaining = totalSamples - offset;
            System.arraycopy(allMicData, offset, frameBuffer, 0, remaining);
            processingRender();
            short[] out = new short[samplesPer10ms];
            processStream(frameBuffer, out);
            double erle = calculateERLE(frameBuffer, out);
            processErle(erle);
            System.arraycopy(out, 0, outputBuffer, offset, samplesPer10ms);
        }

        // 步骤4：处理后的帧 → 字节数组（返回）
        return shortToByteArray(outputBuffer);
    }

    private void processErle(double erle) {
        erleList.add(erle);
        if (erleList.size() >= 100) {
            double total = 0;
            for (Double item : erleList) {
                total += item;
            }
            total = total / 100.0;
            Log.d(TAG, "calculateERLE=" + total);
            erleList.clear();
        }
    }

    private int processingRender() {
        short[] renderBuffer = renderQueue.poll();
        if (renderBuffer == null) {
            renderBuffer = new short[samplesPer10ms];
//            remoteWriter.writePcmData(shortToByteArray(renderBuffer));
            return -1;
        }
//        remoteWriter.writePcmData(shortToByteArray(renderBuffer));
        processReverseStream(renderBuffer, renderBuffer.length);
        return 0;
    }

    private byte[] shortToByteArray(short[] data) {
        ByteBuffer buf = ByteBuffer.allocate(data.length * 2)
                .order(ByteOrder.LITTLE_ENDIAN);
        buf.asShortBuffer().put(data);
        return buf.array();
    }

    public byte[] getRemoteData() {
        byte[] data = remoteQueue.poll();
        if (data == null) {
            data = new byte[AudioConfig.BUFFER_SIZE];
        }
        return data;
    }

    public byte[] getMicData() {
        long timeRemote = new Date().getTime();
        byte[] data = new byte[AudioConfig.BUFFER_SIZE];

        Iterator<MicData> iterator = micQueue.iterator();
        while (iterator.hasNext()) {
            MicData micData = iterator.next();
            if (timeRemote - micData.getTime() > 230) {
                data = micData.data;
                iterator.remove();
                break;
            }
        }

        return data;
    }

    public void setRemoteData(byte[] data) {
        int totalSamples = data.length;
        int offset = 0;
        int samplesPer10ms = AudioConfig.BUFFER_SIZE;
        // 处理完整 10ms 帧
        while (offset + samplesPer10ms <= totalSamples) {
            byte[] frameBuffer = new byte[samplesPer10ms];
            System.arraycopy(data, offset, frameBuffer, 0, samplesPer10ms);
            remoteQueue.offer(frameBuffer);
            offset += samplesPer10ms;
        }
        if (offset < totalSamples) {
            byte[] frameBuffer = new byte[samplesPer10ms];
            Arrays.fill(frameBuffer, (byte) 0);
            int remaining = totalSamples - offset;
            System.arraycopy(data, offset, frameBuffer, 0, remaining);
            remoteQueue.offer(frameBuffer);
        }
    }

    public void setMicData(byte[] data) {
        micQueue.add(new MicData(new Date().getTime(), data));
    }

    private class MicData {
        private long time;
        private byte[] data;

        public MicData(long time, byte[] data) {
            this.time = time;
            this.data = data;
        }

        public long getTime() {
            return time;
        }

        public void setTime(long time) {
            this.time = time;
        }

        public byte[] getData() {
            return data;
        }

        public void setData(byte[] data) {
            this.data = data;
        }
    }

    private native boolean nativeCreateApmInstance(boolean aec3Enable, int nsLevel);

    private native void nativeFreeApmInstance();

    private native int processStream(short[] nearEnd, short[] out);

    private native int processReverseStream(short[] nearEnd, int length);

    private native int set_stream_delay_ms(int delay);
    
    public native int setAecLevel(int level);

    private native int processAdaptiveGain(short[] data, short[] out);

    public byte[] handleProcessAdaptiveGain(byte[] data) {
        short[] allData = new short[data.length / 2];
        short[] agcResult = new short[data.length / 2];
        try {
            ByteBuffer.wrap(data)
                    .order(ByteOrder.LITTLE_ENDIAN)
                    .asShortBuffer()
                    .get(allData);
        } catch (Exception e) {
            e.printStackTrace();
        }
        processAdaptiveGain(allData, agcResult);
        return shortToByteArray(agcResult);
    }

    private final ArrayDeque<short[]> renderQueue = new ArrayDeque<>();
    private final ConcurrentLinkedDeque<byte[]> remoteQueue = new ConcurrentLinkedDeque<>();
    private final ArrayList<MicData> micQueue = new ArrayList<>();

    public void preProcessReverseStreamSamplesPer10ms(byte[] rawReverseData) {
        short[] allData = new short[rawReverseData.length / 2];
        try {
            ByteBuffer.wrap(rawReverseData)
                    .order(ByteOrder.LITTLE_ENDIAN)
                    .asShortBuffer()
                    .get(allData);
        } catch (Exception e) {
            e.printStackTrace();
        }
        processReverseStream(allData, allData.length);
    }

    public void preProcessReverseStream(byte[] rawReverseData) {

//        if (!isRecording) {
//            return;
//        }

        // 2. 字节数组 → short 数组（小端序解析）
        short[] allData = new short[rawReverseData.length / 2];
        try {
            ByteBuffer.wrap(rawReverseData)
                    .order(ByteOrder.LITTLE_ENDIAN)
                    .asShortBuffer()
                    .get(allData);
        } catch (Exception e) {
            e.printStackTrace();
            return;
        }

        double power = calculateAudioPower(allData);
        if (power < 100) {
            return;
        }

        // 3. 拆分超长数据为 10ms 小帧，逐帧处理
        int totalSamples = allData.length;
        int offset = 0; // 帧偏移量

        // 处理完整的 10ms 帧
        while (offset + samplesPer10ms <= totalSamples) {
            short[] frameBuffer = new short[samplesPer10ms];
            // 拷贝当前帧数据到 frameBuffer
            System.arraycopy(allData, offset, frameBuffer, 0, samplesPer10ms);
            // 调用 JNI 处理单帧
//            processReverseStream(frameBuffer, frameBuffer.length);
            renderQueue.offer(frameBuffer);
            // 偏移量递增，处理下一帧
            offset += samplesPer10ms;
        }

        // 处理剩余不足 10ms 的数据（补 0 后处理）
        if (offset < totalSamples) {
            short[] frameBuffer = new short[samplesPer10ms];
            // 清空帧缓冲区
            Arrays.fill(frameBuffer, (short) 0);
            // 拷贝剩余数据
            int remainingSamples = totalSamples - offset;
            System.arraycopy(allData, offset, frameBuffer, 0, remainingSamples);
            // 处理补 0 后的最后一帧
//            processReverseStream(frameBuffer, frameBuffer.length);
            renderQueue.offer(frameBuffer);
        }
    }

    /**
     * 计算音频帧功率（用于ERLE计算）
     * @param audioFrame 音频帧（16位PCM）
     * @return 音频帧功率（非负）
     */
    private double calculateAudioPower(short[] audioFrame) {
        if (audioFrame == null || audioFrame.length == 0) return 0;
        long sumSquare = 0;
        for (short sample : audioFrame) {
            sumSquare += (long) sample * sample;
        }
        return (double) sumSquare / audioFrame.length; // 平均功率
    }

    /**
     * 计算ERLE（回声返回损耗增强）
     * @param nearendNoisy 处理前近端带回声信号
     * @param nearendClean AEC处理后消回声信号
     * @return ERLE值（dB）
     */
    private double calculateERLE(short[] nearendNoisy, short[] nearendClean) {
        double powerNoisy = calculateAudioPower(nearendNoisy);
        double powerClean = calculateAudioPower(nearendClean);

        // 避免除零错误（静音帧）
        if (powerNoisy < 1e-6 || powerClean < 1e-6) return 0;

        // 计算ERLE（10*log10(带回声功率/消回声功率)）
        return 10 * Math.log10(powerNoisy / powerClean);
    }



}
