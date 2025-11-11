import numpy as np
import tensorflow as tf
from tensorflow import keras
from sklearn.preprocessing import StandardScaler
import os
import logging
from datetime import datetime

logger = logging.getLogger(__name__)

class ThreatPredictor:
    """LSTM-based threat prediction model"""
    
    def __init__(self, model_path='models/threat_predictor.h5'):
        self.model_path = model_path
        self.scaler = StandardScaler()
        self.threat_classes = ['normal', 'wildfire', 'flood', 'drought', 'storm', 'pollution']
        
        # Ensure models directory exists
        os.makedirs(os.path.dirname(model_path), exist_ok=True)
        
        if os.path.exists(model_path):
            try:
                self.model = keras.models.load_model(model_path)
                logger.info(f"✅ Threat Predictor loaded from saved model: {model_path}")
            except Exception as e:
                logger.error(f"Failed to load saved model: {e}")
                try:
                    self.model = self._build_model()
                    logger.warning(f"⚠️ Created new Threat Predictor model")
                except Exception as build_error:
                    logger.critical(f"Failed to build new model: {build_error}")
                    raise RuntimeError(f"Cannot initialize Threat Predictor: {build_error}")
        else:
            try:
                self.model = self._build_model()
                logger.warning(f"⚠️ No saved model found, created new Threat Predictor model")
            except Exception as e:
                logger.critical(f"Failed to build new model: {e}")
                raise RuntimeError(f"Cannot initialize Threat Predictor: {e}")
    
    def _build_model(self):
        """Build LSTM threat prediction model"""
        model = keras.Sequential([
            keras.layers.LSTM(64, return_sequences=True, input_shape=(15, 6)),
            keras.layers.Dropout(0.2),
            keras.layers.LSTM(32),
            keras.layers.Dropout(0.2),
            keras.layers.Dense(32, activation='relu'),
            keras.layers.Dense(6, activation='softmax')
        ])
        model.compile(optimizer='adam', loss='categorical_crossentropy', metrics=['accuracy'])
        return model
    
    def predict_threat(self, data_history):
        """Predict environmental threat from recent data using saved model"""
        try:
            if len(data_history) < 15:
                return {
                    'threat_type': 'normal',
                    'confidence': 0.0,
                    'severity': 'insufficient_data',
                    'message': 'Need at least 15 data points for prediction'
                }
            
            features = self._extract_features(data_history[-15:])
            X = np.array(features).reshape(1, 15, 6)
            
            prediction = self.model.predict(X, verbose=0)
            threat_idx = np.argmax(prediction[0])
            confidence = float(prediction[0][threat_idx])
            threat_type = self.threat_classes[threat_idx]
            
            severity = self._calculate_severity(confidence, threat_type)
            
            return {
                'threat_type': threat_type,
                'confidence': round(confidence * 100, 1),
                'severity': severity,
                'model_source': 'saved_lstm_model',
                'all_probabilities': {
                    self.threat_classes[i]: round(float(prediction[0][i]) * 100, 1)
                    for i in range(len(self.threat_classes))
                },
                'prediction_timestamp': tf.timestamp().numpy() if hasattr(tf, 'timestamp') else 'unknown'
            }
        except Exception as e:
            logger.error(f"Threat prediction error: {e}")
            return {
                'threat_type': 'normal',
                'confidence': 0.0,
                'severity': 'error',
                'error': str(e),
                'model_source': 'error_fallback'
            }
    
    def _extract_features(self, data_history):
        """Extract features from data history"""
        features = []
        for data in data_history:
            features.append([
                data.get('temperature', 22),
                data.get('humidity', 60),
                data.get('barometric_pressure', 1013),
                data.get('air_quality_pm25', 35),
                data.get('co2_level', 420),
                data.get('light_intensity', 25000)
            ])
        return features
    
    def _calculate_severity(self, confidence, threat_type):
        """Calculate threat severity based on ML model confidence"""
        if threat_type == 'normal':
            return 'none'
        elif confidence > 0.85:
            return 'critical'
        elif confidence > 0.70:
            return 'high'
        elif confidence > 0.50:
            return 'medium'
        elif confidence > 0.30:
            return 'low'
        else:
            return 'very_low'
    
    def save_model(self):
        """Save the current model"""
        try:
            os.makedirs(os.path.dirname(self.model_path), exist_ok=True)
            self.model.save(self.model_path)
            logger.info(f"✅ Threat Predictor model saved to {self.model_path}")
        except Exception as e:
            logger.error(f"Failed to save Threat Predictor model: {e}")


class EnvironmentalAnomalyDetector:
    """LSTM Autoencoder for anomaly detection"""
    
    def __init__(self, model_path='models/anomaly_detector.h5'):
        self.model_path = model_path
        self.scaler = StandardScaler()
        self.threshold = 0.5
        
        # Ensure models directory exists
        os.makedirs(os.path.dirname(model_path), exist_ok=True)
        
        if os.path.exists(model_path):
            try:
                self.model = keras.models.load_model(model_path)
                logger.info(f"✅ Anomaly Detector loaded from saved model: {model_path}")
            except Exception as e:
                logger.error(f"Failed to load saved model: {e}")
                self.model = self._build_model()
                logger.warning(f"⚠️ Created new Anomaly Detector model")
        else:
            self.model = self._build_model()
            logger.warning(f"⚠️ No saved model found, created new Anomaly Detector model")
    
    def _build_model(self):
        """Build LSTM autoencoder"""
        model = keras.Sequential([
            keras.layers.LSTM(32, activation='relu', return_sequences=True, input_shape=(10, 6)),
            keras.layers.LSTM(16, activation='relu', return_sequences=False),
            keras.layers.RepeatVector(10),
            keras.layers.LSTM(16, activation='relu', return_sequences=True),
            keras.layers.LSTM(32, activation='relu', return_sequences=True),
            keras.layers.TimeDistributed(keras.layers.Dense(6))
        ])
        model.compile(optimizer='adam', loss='mse')
        return model
    
    def detect_anomaly(self, data_history):
        """Detect anomalies in recent data"""
        try:
            if len(data_history) < 10:
                return {'is_anomaly': False, 'anomaly_score': 0.0, 'status': 'insufficient_data'}
            
            features = self._extract_features(data_history[-10:])
            X = np.array(features).reshape(1, 10, 6)
            
            reconstruction = self.model.predict(X, verbose=0)
            mse = np.mean(np.square(X - reconstruction))
            
            is_anomaly = mse > self.threshold
            
            return {
                'is_anomaly': bool(is_anomaly),
                'anomaly_score': round(float(mse), 4),
                'threshold': self.threshold,
                'status': 'anomaly_detected' if is_anomaly else 'normal'
            }
        except Exception as e:
            logger.error(f"Anomaly detection error: {e}")
            return {'is_anomaly': False, 'anomaly_score': 0.0, 'error': str(e)}
    
    def _extract_features(self, data_history):
        """Extract features from data history"""
        features = []
        for data in data_history:
            features.append([
                data.get('temperature', 22),
                data.get('humidity', 60),
                data.get('barometric_pressure', 1013),
                data.get('air_quality_pm25', 35),
                data.get('co2_level', 420),
                data.get('light_intensity', 25000)
            ])
        return features
    
    def train_on_normal_data(self, data_history):
        """Train model on normal data and save"""
        try:
            if len(data_history) < 100:
                return
            
            features = self._extract_features(data_history[-100:])
            X = np.array(features).reshape(-1, 10, 6)
            
            self.model.fit(X, X, epochs=5, batch_size=32, verbose=0)
            
            # Save the trained model
            os.makedirs(os.path.dirname(self.model_path), exist_ok=True)
            self.model.save(self.model_path)
            logger.info(f"✅ Anomaly detector retrained and saved to {self.model_path}")
        except Exception as e:
            logger.error(f"Training error: {e}")
    
    def save_model(self):
        """Save the current model"""
        try:
            os.makedirs(os.path.dirname(self.model_path), exist_ok=True)
            self.model.save(self.model_path)
            logger.info(f"✅ Anomaly Detector model saved to {self.model_path}")
        except Exception as e:
            logger.error(f"Failed to save Anomaly Detector model: {e}")


class EnvironmentalPredictor:
    """LSTM-based environmental forecasting model"""
    
    def __init__(self, model_path='models/environmental_predictor.h5'):
        self.model_path = model_path
        self.scaler = StandardScaler()
        
        # Ensure models directory exists
        os.makedirs(os.path.dirname(model_path), exist_ok=True)
        
        if os.path.exists(model_path):
            try:
                self.model = keras.models.load_model(model_path)
                logger.info(f"✅ Environmental Predictor loaded from saved model: {model_path}")
            except Exception as e:
                logger.error(f"Failed to load saved model: {e}")
                self.model = self._build_model()
                logger.warning(f"⚠️ Created new Environmental Predictor model")
        else:
            self.model = self._build_model()
            logger.warning(f"⚠️ No saved model found, created new Environmental Predictor model")
    
    def _build_model(self):
        """Build LSTM forecasting model"""
        model = keras.Sequential([
            keras.layers.LSTM(64, return_sequences=True, input_shape=(20, 6)),
            keras.layers.Dropout(0.2),
            keras.layers.LSTM(32),
            keras.layers.Dropout(0.2),
            keras.layers.Dense(32, activation='relu'),
            keras.layers.Dense(6)
        ])
        model.compile(optimizer='adam', loss='mse', metrics=['mae'])
        return model
    
    def predict_next(self, data_history):
        """Predict next 30-minute environmental values using saved model"""
        try:
            if len(data_history) < 20:
                return {
                    'error': 'insufficient_data',
                    'message': 'Need at least 20 data points for prediction'
                }
            
            features = self._extract_features(data_history[-20:])
            X = np.array(features).reshape(1, 20, 6)
            
            prediction = self.model.predict(X, verbose=0)[0]
            
            return {
                'temperature': round(float(prediction[0]), 1),
                'humidity': round(float(prediction[1]), 1),
                'barometric_pressure': round(float(prediction[2]), 1),
                'air_quality_pm25': round(float(prediction[3]), 1),
                'co2_level': round(float(prediction[4]), 1),
                'light_intensity': round(float(prediction[5]), 1),
                'forecast_period': '30 minutes',
                'model_source': 'saved_lstm_model',
                'confidence': 'high'
            }
        except Exception as e:
            logger.error(f"Environmental prediction error: {e}")
            return {
                'error': str(e),
                'model_source': 'error_fallback'
            }
    
    def save_model(self):
        """Save the current model"""
        try:
            os.makedirs(os.path.dirname(self.model_path), exist_ok=True)
            self.model.save(self.model_path)
            logger.info(f"✅ Environmental Predictor model saved to {self.model_path}")
        except Exception as e:
            logger.error(f"Failed to save Environmental Predictor model: {e}")
    
    def _extract_features(self, data_history):
        """Extract features from data history"""
        features = []
        for data in data_history:
            features.append([
                data.get('temperature', 22),
                data.get('humidity', 60),
                data.get('barometric_pressure', 1013),
                data.get('air_quality_pm25', 35),
                data.get('co2_level', 420),
                data.get('light_intensity', 25000)
            ])
        return features
