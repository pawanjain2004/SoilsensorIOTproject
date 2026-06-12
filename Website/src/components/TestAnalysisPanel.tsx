import { useState, useEffect, useRef } from 'react';
import { SensorReading } from '../types';
import { ChartPanel } from './ChartPanel';
import { analyzeWithGemini } from '../utils/geminiApi';
import { generateInsightsPdf } from '../utils/generatePdf';
import { Play, Square, FileDown, Loader2, AlertCircle, CheckCircle } from 'lucide-react';

interface TestAnalysisPanelProps {
  readings: SensorReading[];
  latestTs?: number | null;
}

export function TestAnalysisPanel({ readings, latestTs }: TestAnalysisPanelProps) {
  const [isCollecting, setIsCollecting] = useState(false);
  const [timeRemaining, setTimeRemaining] = useState(60);
  const [collectedData, setCollectedData] = useState<SensorReading[]>([]);
  const [isAnalyzing, setIsAnalyzing] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const timerRef = useRef<NodeJS.Timeout | null>(null);
  const startTsRef = useRef<number | null>(null); // Track starting ts value from readings
  const collectedTsRef = useRef<Set<number>>(new Set());
  const lastReadingsLengthRef = useRef<number>(0);

  // Track new readings when collecting
  useEffect(() => {
    if (isCollecting) {
      // If we just started and have no readings yet, wait for data to arrive
      if (startTsRef.current === null && readings.length === 0) {
        // Just wait - data will be collected when it arrives
        return;
      }

      // If we just started and have readings, record the current max ts as our starting point
      if (startTsRef.current === null && readings.length > 0) {
        const maxTs = Math.max(...readings.map(r => r.ts));
        startTsRef.current = maxTs;
        // Collect all current readings at start
        readings.forEach(r => {
          if (!collectedTsRef.current.has(r.ts)) {
            collectedTsRef.current.add(r.ts);
          }
        });
        setCollectedData([...readings].sort((a, b) => a.ts - b.ts));
        lastReadingsLengthRef.current = readings.length;
        return;
      }

      // Track new readings that arrive after collection started
      if (readings.length > 0) {
        // Check for new readings by comparing with what we've already collected
        const newReadings = readings.filter(
          r => !collectedTsRef.current.has(r.ts) && 
                (startTsRef.current === null || r.ts > startTsRef.current)
        );
        
        if (newReadings.length > 0) {
          // If this is the first reading after starting with no data, set startTsRef
          if (startTsRef.current === null && newReadings.length > 0) {
            startTsRef.current = Math.max(...newReadings.map(r => r.ts));
          }
          
          newReadings.forEach(r => collectedTsRef.current.add(r.ts));
          setCollectedData(prev => {
            const combined = [...prev, ...newReadings];
            // Sort by timestamp ascending for charts
            return combined.sort((a, b) => a.ts - b.ts);
          });
        }
        lastReadingsLengthRef.current = readings.length;
      }
    } else if (!isCollecting) {
      // Reset when not collecting
      startTsRef.current = null;
      collectedTsRef.current.clear();
      lastReadingsLengthRef.current = 0;
    }
  }, [readings, isCollecting]);

  useEffect(() => {
    if (isCollecting) {
      timerRef.current = setInterval(() => {
        setTimeRemaining(prev => {
          if (prev <= 1) {
            handleStopCollection();
            return 0;
          }
          return prev - 1;
        });
      }, 1000);
    } else {
      if (timerRef.current) {
        clearInterval(timerRef.current);
        timerRef.current = null;
      }
    }

    return () => {
      if (timerRef.current) {
        clearInterval(timerRef.current);
      }
    };
  }, [isCollecting]);

  const handleStartCollection = () => {
    setIsCollecting(true);
    setTimeRemaining(60);
    setCollectedData([]);
    setError(null);
    collectedTsRef.current.clear();
    startTsRef.current = null; // Will be set in useEffect when readings arrive
    lastReadingsLengthRef.current = 0; // Reset to trigger initial collection
  };

  const handleStopCollection = () => {
    setIsCollecting(false);
    if (timerRef.current) {
      clearInterval(timerRef.current);
      timerRef.current = null;
    }
  };

  const handleAnalyzeAndGeneratePdf = async () => {
    if (collectedData.length === 0) {
      setError('No data collected. Please collect data first.');
      return;
    }

    setIsAnalyzing(true);
    setError(null);

    try {
      // Call Gemini API
      const insights = await analyzeWithGemini(collectedData);
      
      // Generate PDF
      generateInsightsPdf(collectedData, insights, latestTs);
      
      setError(null);
    } catch (err) {
      const errorMessage = err instanceof Error ? err.message : 'Failed to analyze data';
      setError(`Error: ${errorMessage}`);
      console.error('Analysis error:', err);
    } finally {
      setIsAnalyzing(false);
    }
  };

  return (
    <div className="bg-white rounded-lg shadow-md p-6 border border-gray-200 mb-8">
      <div className="flex items-center justify-between mb-6">
        <div>
          <h2 className="text-2xl font-bold text-gray-900">1-Minute Test Analysis</h2>
          <p className="text-sm text-gray-600 mt-1">
            Collect data for 1 minute and generate AI-powered insights
          </p>
        </div>
        <div className="flex gap-3">
          {!isCollecting ? (
            <button
              onClick={handleStartCollection}
              className="inline-flex items-center px-4 py-2 bg-green-600 text-white rounded-lg hover:bg-green-700 transition-colors"
            >
              <Play className="h-5 w-5 mr-2" />
              Start Test
            </button>
          ) : (
            <button
              onClick={handleStopCollection}
              className="inline-flex items-center px-4 py-2 bg-red-600 text-white rounded-lg hover:bg-red-700 transition-colors"
            >
              <Square className="h-5 w-5 mr-2" />
              Stop
            </button>
          )}
        </div>
      </div>

      {isCollecting && (
        <div className="mb-6 p-4 bg-blue-50 rounded-lg border border-blue-200">
          <div className="flex items-center justify-between">
            <div className="flex items-center">
              <Loader2 className="h-5 w-5 text-blue-600 animate-spin mr-2" />
              <span className="text-blue-800 font-semibold">
                Collecting data... {timeRemaining}s remaining
              </span>
            </div>
            <div className="text-blue-600 font-bold text-lg">
              {collectedData.length} reading{collectedData.length !== 1 ? 's' : ''} collected
            </div>
          </div>
          <div className="mt-3 w-full bg-blue-200 rounded-full h-2">
            <div
              className="bg-blue-600 h-2 rounded-full transition-all duration-1000"
              style={{ width: `${((60 - timeRemaining) / 60) * 100}%` }}
            />
          </div>
        </div>
      )}

      {collectedData.length > 0 && !isCollecting && (
        <div className="mb-6">
          <div className="flex items-center justify-between mb-4">
            <div className="flex items-center text-green-600">
              <CheckCircle className="h-5 w-5 mr-2" />
              <span className="font-semibold">
                Collection complete: {collectedData.length} readings collected
              </span>
            </div>
            <button
              onClick={handleAnalyzeAndGeneratePdf}
              disabled={isAnalyzing}
              className="inline-flex items-center px-4 py-2 bg-purple-600 text-white rounded-lg hover:bg-purple-700 transition-colors disabled:bg-gray-400"
            >
              {isAnalyzing ? (
                <>
                  <Loader2 className="h-5 w-5 mr-2 animate-spin" />
                  Analyzing...
                </>
              ) : (
                <>
                  <FileDown className="h-5 w-5 mr-2" />
                  Generate PDF Report
                </>
              )}
            </button>
          </div>

          {/* Show collected data chart */}
          <div className="mt-4">
            <ChartPanel readings={collectedData} latestTs={latestTs} />
          </div>
        </div>
      )}

      {error && (
        <div className="mt-4 p-4 bg-red-50 border border-red-200 rounded-lg">
          <div className="flex items-center">
            <AlertCircle className="h-5 w-5 text-red-600 mr-2" />
            <span className="text-red-800">{error}</span>
          </div>
        </div>
      )}
    </div>
  );
}
