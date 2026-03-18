import { startTransition, useEffect, useMemo, useState } from "react";

import {
  Alert,
  App as AntdApp,
  Button,
  Card,
  Col,
  Collapse,
  ConfigProvider,
  Divider,
  Input,
  Layout,
  Row,
  Space,
  Tag,
  Tabs,
  Typography,
} from "antd";
import {
  CalculatorOutlined,
  CheckCircleFilled,
  CopyOutlined,
  ExperimentOutlined,
  FunctionOutlined,
  PartitionOutlined,
  PlayCircleOutlined,
  RadarChartOutlined,
  ReloadOutlined,
  ThunderboltOutlined,
} from "@ant-design/icons";

import { invokeStringExport, warmupWasmModule } from "./wasmClient.js";

const { Header, Content } = Layout;
const { Title, Paragraph, Text } = Typography;
const { TextArea } = Input;

const initialMatrixA = `1 0 0 1
0 1 1 0
1 1 0 0
0 0 1 1`;

const initialMatrixB = `1 0 1 0
0 1 0 1
1 1 1 0
0 0 1 1`;

const initialGf2mMatrix = `0x2 0x3
0x1 0x0`;

const initialLowXorMatrix = `1 0 1
0 1 1
1 1 0`;

function prettyPrint(result) {
  return JSON.stringify(result, null, 2);
}

function summarizeResult(result) {
  if (!result || result.ok === false) {
    return [];
  }

  return [
    result.rows != null && result.cols != null ? `${result.rows} x ${result.cols}` : null,
    result.degree != null ? `degree ${result.degree}` : null,
    result.fieldDegree != null ? `field degree ${result.fieldDegree}` : null,
    result.binaryRows != null && result.binaryCols != null
      ? `binary ${result.binaryRows} x ${result.binaryCols}`
      : null,
    result.value != null ? `value ${result.value}` : null,
    result.xorCount != null ? `xor count ${result.xorCount}` : null,
  ].filter(Boolean);
}

function ResultCard({ title, result, placeholder, onCopy }) {
  const summary = summarizeResult(result);

  return (
    <Card
      title={title}
      extra={
        result ? (
          <Button icon={<CopyOutlined />} onClick={onCopy}>
            Copy
          </Button>
        ) : null
      }
      className="glass-card h-full"
    >
      {!result ? (
        <div className="grid min-h-[260px] place-items-center content-center gap-3 text-center text-slate-500">
          <ExperimentOutlined className="text-4xl text-teal-700" />
          <Paragraph className="!mb-0">{placeholder}</Paragraph>
        </div>
      ) : (
        <Space direction="vertical" size={16} className="w-full">
          <Space wrap>
            <Tag
              color={result.ok === false ? "error" : "success"}
              icon={result.ok === false ? <RadarChartOutlined /> : <CheckCircleFilled />}
            >
              {result.ok === false ? "Error" : "Completed"}
            </Tag>
            {summary.map((item) => (
              <Tag key={item}>{item}</Tag>
            ))}
          </Space>

          {result.message ? <Alert type="info" showIcon message={result.message} /> : null}
          {result.error ? <Alert type="error" showIcon message={result.error} /> : null}

          {result.matrixText ? (
            <div>
              <Text className="section-title">Matrix Output</Text>
              <TextArea
                className="result-textarea"
                value={result.matrixText}
                readOnly
                autoSize={{ minRows: 8, maxRows: 16 }}
              />
            </div>
          ) : null}

          {result.reportText ? (
            <div>
              <Text className="section-title">Report</Text>
              <TextArea
                className="result-textarea"
                value={result.reportText}
                readOnly
                autoSize={{ minRows: 10, maxRows: 20 }}
              />
            </div>
          ) : null}

          <Collapse
            size="small"
            items={[
              {
                key: "raw",
                label: "Raw JSON",
                children: (
                  <TextArea
                    className="result-textarea"
                    value={prettyPrint(result)}
                    readOnly
                    autoSize={{ minRows: 8, maxRows: 18 }}
                  />
                ),
              },
            ]}
          />
        </Space>
      )}
    </Card>
  );
}

function MetricStrip({ isRuntimeReady, runtimeStatus, activeResultCount }) {
  return (
    <Row gutter={[16, 16]} className="mb-5">
      <Col xs={12} md={6}>
        <Card className="glass-card">
          <div className="space-y-2">
            <div className="text-[11px] font-bold uppercase tracking-[0.16em] text-slate-500">
              Status
            </div>
            <div className="text-lg font-semibold text-slate-900">
              {isRuntimeReady ? "Ready" : "Starting"}
            </div>
          </div>
        </Card>
      </Col>
      <Col xs={12} md={6}>
        <Card className="glass-card">
          <div className="space-y-2">
            <div className="text-[11px] font-bold uppercase tracking-[0.16em] text-slate-500">
              Workspace
            </div>
            <div className="text-lg font-semibold text-slate-900">3 analysis tabs</div>
          </div>
        </Card>
      </Col>
      <Col xs={12} md={6}>
        <Card className="glass-card">
          <div className="space-y-2">
            <div className="text-[11px] font-bold uppercase tracking-[0.16em] text-slate-500">
              Examples
            </div>
            <div className="text-lg font-semibold text-slate-900">Ready to load</div>
          </div>
        </Card>
      </Col>
      <Col xs={12} md={6}>
        <Card className="glass-card">
          <div className="space-y-2">
            <div className="text-[11px] font-bold uppercase tracking-[0.16em] text-slate-500">
              Results
            </div>
            <div className="text-lg font-semibold text-slate-900">{activeResultCount} open</div>
          </div>
        </Card>
      </Col>
      <Col span={24}>
        <Alert
          banner
          type={isRuntimeReady ? "success" : "warning"}
          message={runtimeStatus}
          showIcon
        />
      </Col>
    </Row>
  );
}

function Gf2Tab({
  isRuntimeReady,
  busyKey,
  matrixA,
  matrixB,
  matrixExponent,
  gf2Output,
  setMatrixA,
  setMatrixB,
  setMatrixExponent,
  runAction,
  copyResult,
}) {
  return (
    <Row gutter={[20, 20]}>
      <Col xs={24} xl={14}>
        <Card
          className="glass-card h-full"
          title="GF(2) Matrix Workbench"
          extra={
            <Button
              icon={<ReloadOutlined />}
              onClick={() => {
                setMatrixA(initialMatrixA);
                setMatrixB(initialMatrixB);
                setMatrixExponent("3");
              }}
            >
              Load Example
            </Button>
          }
        >
          <Paragraph type="secondary">
            Work with square binary matrices. Rows can be spaced or compact.
          </Paragraph>

          <Row gutter={[16, 16]}>
            <Col xs={24} lg={12}>
              <Text className="section-title">Matrix A</Text>
              <TextArea
                value={matrixA}
                onChange={(event) => setMatrixA(event.target.value)}
                autoSize={{ minRows: 10, maxRows: 18 }}
              />
            </Col>
            <Col xs={24} lg={12}>
              <Text className="section-title">Matrix B</Text>
              <TextArea
                value={matrixB}
                onChange={(event) => setMatrixB(event.target.value)}
                autoSize={{ minRows: 10, maxRows: 18 }}
              />
            </Col>
          </Row>

          <Divider />

          <Space wrap size={[12, 12]}>
            <Input
              addonBefore="Exponent k"
              value={matrixExponent}
              onChange={(event) => setMatrixExponent(event.target.value)}
              className="w-full md:!w-[190px]"
            />
            <Button
              type="primary"
              icon={<PartitionOutlined />}
              loading={busyKey === "gf2-matmul"}
              disabled={!isRuntimeReady}
              onClick={() => runAction("gf2-matmul", "mt_gf2_matmul_json", [matrixA, matrixB], "gf2")}
            >
              Multiply
            </Button>
            <Button
              icon={<FunctionOutlined />}
              loading={busyKey === "gf2-inv"}
              disabled={!isRuntimeReady}
              onClick={() => runAction("gf2-inv", "mt_gf2_inv_json", [matrixA], "gf2")}
            >
              Invert A
            </Button>
            <Button
              icon={<CalculatorOutlined />}
              loading={busyKey === "gf2-det"}
              disabled={!isRuntimeReady}
              onClick={() => runAction("gf2-det", "mt_gf2_det_json", [matrixA], "gf2")}
            >
              det(A)
            </Button>
            <Button
              icon={<ThunderboltOutlined />}
              loading={busyKey === "gf2-branch"}
              disabled={!isRuntimeReady}
              onClick={() => runAction("gf2-branch", "mt_gf2_branch_json", [matrixA], "gf2")}
            >
              branch(A)
            </Button>
            <Button
              icon={<PlayCircleOutlined />}
              loading={busyKey === "gf2-pow"}
              disabled={!isRuntimeReady}
              onClick={() => runAction("gf2-pow", "mt_gf2_pow_json", [matrixA, matrixExponent], "gf2")}
            >
              A^k
            </Button>
          </Space>
        </Card>
      </Col>

      <Col xs={24} xl={10}>
        <ResultCard
          title="GF(2) Result"
          result={gf2Output}
          placeholder="Run one GF(2) action to inspect the matrix result, derived value, and raw JSON payload."
          onCopy={() => copyResult(gf2Output)}
        />
      </Col>
    </Row>
  );
}

function Gf2mTab({
  isRuntimeReady,
  busyKey,
  modulus,
  element,
  generatorPower,
  gf2mMatrix,
  gf2mElementOutput,
  gf2mMatrixOutput,
  setModulus,
  setElement,
  setGeneratorPower,
  setGf2mMatrix,
  runAction,
  copyResult,
}) {
  return (
    <Row gutter={[20, 20]}>
      <Col xs={24} xl={12}>
        <Card
          className="glass-card h-full"
          title="GF(2^m) Element"
          extra={
            <Button
              icon={<ReloadOutlined />}
              onClick={() => {
                setModulus("0x13");
                setElement("0x2");
                setGeneratorPower("1");
              }}
            >
              Load Example
            </Button>
          }
        >
          <Paragraph type="secondary">
            Generate a binary multiplication matrix from one field element or a generator power.
          </Paragraph>
          <Space direction="vertical" size={14} className="w-full">
            <Input addonBefore="Modulus p(x)" value={modulus} onChange={(event) => setModulus(event.target.value)} />
            <Input addonBefore="Element a" value={element} onChange={(event) => setElement(event.target.value)} />
            <Input addonBefore="L power k" value={generatorPower} onChange={(event) => setGeneratorPower(event.target.value)} />
            <Space wrap>
              <Button
                type="primary"
                icon={<PlayCircleOutlined />}
                loading={busyKey === "gf2m-element"}
                disabled={!isRuntimeReady}
                onClick={() => runAction("gf2m-element", "mt_gf2m_element_to_json", [modulus, element], "gf2m-element")}
              >
                Element to Matrix
              </Button>
              <Button
                icon={<FunctionOutlined />}
                loading={busyKey === "gf2m-generator"}
                disabled={!isRuntimeReady}
                onClick={() =>
                  runAction("gf2m-generator", "mt_gf2m_generator_power_to_json", [modulus, generatorPower], "gf2m-element")
                }
              >
                L^k to Matrix
              </Button>
            </Space>
          </Space>
        </Card>
      </Col>

      <Col xs={24} xl={12}>
        <ResultCard
          title="Element Result"
          result={gf2mElementOutput}
          placeholder="Generate an element matrix or generator power to inspect the binary form and metadata."
          onCopy={() => copyResult(gf2mElementOutput)}
        />
      </Col>

      <Col span={24}>
        <Row gutter={[20, 20]}>
          <Col xs={24} xl={12}>
            <Card
              className="glass-card h-full"
              title="GF(2^m) Matrix Expansion"
              extra={
                <Button icon={<ReloadOutlined />} onClick={() => setGf2mMatrix(initialGf2mMatrix)}>
                  Load Example
                </Button>
              }
            >
              <Paragraph type="secondary">
                Expand a field matrix into its binary block matrix using the active modulus.
              </Paragraph>
              <Space direction="vertical" size={14} className="w-full">
                <Input addonBefore="Modulus p(x)" value={modulus} onChange={(event) => setModulus(event.target.value)} />
                <div>
                  <Text className="section-title">GF(2^m) Matrix</Text>
                  <TextArea
                    value={gf2mMatrix}
                    onChange={(event) => setGf2mMatrix(event.target.value)}
                    autoSize={{ minRows: 10, maxRows: 18 }}
                  />
                </div>
                <Button
                  type="primary"
                  icon={<PartitionOutlined />}
                  loading={busyKey === "gf2m-matrix"}
                  disabled={!isRuntimeReady}
                  onClick={() => runAction("gf2m-matrix", "mt_gf2m_matrix_to_json", [modulus, gf2mMatrix], "gf2m-matrix")}
                >
                  Expand to Binary
                </Button>
              </Space>
            </Card>
          </Col>

          <Col xs={24} xl={12}>
            <ResultCard
              title="Matrix Expansion Result"
              result={gf2mMatrixOutput}
              placeholder="Expand one GF(2^m) matrix to inspect the binary block matrix and dimensions."
              onCopy={() => copyResult(gf2mMatrixOutput)}
            />
          </Col>
        </Row>
      </Col>
    </Row>
  );
}

function LowXorTab({
  isRuntimeReady,
  busyKey,
  lowXorMatrix,
  lowXorOutput,
  setLowXorMatrix,
  runAction,
  copyResult,
}) {
  return (
    <Row gutter={[20, 20]}>
      <Col xs={24} xl={11}>
        <Card
          className="glass-card h-full"
          title="Low-Xor Search"
          extra={
            <Button icon={<ReloadOutlined />} onClick={() => setLowXorMatrix(initialLowXorMatrix)}>
              Load Example
            </Button>
          }
        >
          <Paragraph type="secondary">
            Run one reduction attempt and inspect the produced report, xor count, and reduced structure.
          </Paragraph>
          <Text className="section-title">Input Matrix</Text>
          <TextArea
            value={lowXorMatrix}
            onChange={(event) => setLowXorMatrix(event.target.value)}
            autoSize={{ minRows: 14, maxRows: 22 }}
          />
          <Divider />
          <Button
            type="primary"
            icon={<RadarChartOutlined />}
            loading={busyKey === "lowxor"}
            disabled={!isRuntimeReady}
            onClick={() => runAction("lowxor", "mt_low_xor_once_json", [lowXorMatrix], "lowxor")}
          >
            Run Low-Xor Once
          </Button>
        </Card>
      </Col>

      <Col xs={24} xl={13}>
        <ResultCard
          title="Low-Xor Result"
          result={lowXorOutput}
          placeholder="Run a low-xor pass to inspect xor count and the generated reduction report."
          onCopy={() => copyResult(lowXorOutput)}
        />
      </Col>
    </Row>
  );
}

function MatrixToolsWorkbench() {
  const { message } = AntdApp.useApp();

  const [runtimeStatus, setRuntimeStatus] = useState("Starting computation engine...");
  const [isRuntimeReady, setIsRuntimeReady] = useState(false);
  const [busyKey, setBusyKey] = useState(null);

  const [matrixA, setMatrixA] = useState(initialMatrixA);
  const [matrixB, setMatrixB] = useState(initialMatrixB);
  const [matrixExponent, setMatrixExponent] = useState("3");
  const [gf2Output, setGf2Output] = useState(null);

  const [modulus, setModulus] = useState("0x13");
  const [element, setElement] = useState("0x2");
  const [generatorPower, setGeneratorPower] = useState("1");
  const [gf2mMatrix, setGf2mMatrix] = useState(initialGf2mMatrix);
  const [gf2mElementOutput, setGf2mElementOutput] = useState(null);
  const [gf2mMatrixOutput, setGf2mMatrixOutput] = useState(null);

  const [lowXorMatrix, setLowXorMatrix] = useState(initialLowXorMatrix);
  const [lowXorOutput, setLowXorOutput] = useState(null);

  useEffect(() => {
    let cancelled = false;

    warmupWasmModule()
      .then(() => {
        if (!cancelled) {
          setIsRuntimeReady(true);
          setRuntimeStatus("Computation engine is ready.");
        }
      })
      .catch((error) => {
        if (!cancelled) {
          setIsRuntimeReady(false);
          const nextMessage = error instanceof Error ? error.message : String(error);
          setRuntimeStatus(`Failed to start computation engine: ${nextMessage}`);
        }
      });

    return () => {
      cancelled = true;
    };
  }, []);

  const activeResultCount = useMemo(
    () => [gf2Output, gf2mElementOutput, gf2mMatrixOutput, lowXorOutput].filter(Boolean).length,
    [gf2Output, gf2mElementOutput, gf2mMatrixOutput, lowXorOutput]
  );

  async function runAction(actionKey, functionName, args, target) {
    setBusyKey(actionKey);
    try {
      const result = await invokeStringExport(functionName, args);
      startTransition(() => {
        if (target === "gf2") {
          setGf2Output(result);
        } else if (target === "gf2m-element") {
          setGf2mElementOutput(result);
        } else if (target === "gf2m-matrix") {
          setGf2mMatrixOutput(result);
        } else if (target === "lowxor") {
          setLowXorOutput(result);
        }
      });
      if (result.ok === false) {
        message.error(result.error ?? "The action returned an error.");
      } else {
        message.success(result.message ?? "Completed.");
      }
    } catch (error) {
      const nextMessage = error instanceof Error ? error.message : String(error);
      const failure = { ok: false, error: nextMessage };
      startTransition(() => {
        if (target === "gf2") {
          setGf2Output(failure);
        } else if (target === "gf2m-element") {
          setGf2mElementOutput(failure);
        } else if (target === "gf2m-matrix") {
          setGf2mMatrixOutput(failure);
        } else if (target === "lowxor") {
          setLowXorOutput(failure);
        }
        setRuntimeStatus(`Operation failed: ${nextMessage}`);
      });
      message.error(nextMessage);
    } finally {
      setBusyKey(null);
    }
  }

  async function copyResult(result) {
    if (!result) {
      return;
    }
    await navigator.clipboard.writeText(prettyPrint(result));
    message.success("Result copied to clipboard.");
  }

  return (
    <Layout className="matrix-shell">
      <Header className="h-auto bg-transparent px-3 pb-4 pt-7 md:px-6">
        <div className="glass-card mx-auto max-w-[1360px] rounded-[28px] bg-[linear-gradient(135deg,rgba(255,251,241,0.94),rgba(240,249,246,0.92))] px-5 py-6 md:px-8 md:py-8">
          <div className="grid gap-8 lg:grid-cols-[minmax(0,1.3fr)_320px] lg:items-end">
            <div>
              <Tag color="processing" className="mb-4 text-[12px] uppercase tracking-[0.16em]">
                Matrix Tools
              </Tag>
              <Title className="!mb-0 max-w-[9ch] !font-serif !text-[clamp(2.2rem,5vw,4.8rem)] !leading-[0.92] !text-matrix-ink">
                Binary Matrix Lab
              </Title>
              <Paragraph className="mt-4 mb-0 max-w-[58ch] text-base leading-7 text-matrix-muted">
                A focused browser workspace for binary matrix algebra, finite-field expansion,
                and low-xor analysis.
              </Paragraph>
            </div>
            <div className="rounded-[24px] border border-slate-900/8 bg-white/55 p-5">
              <Text className="section-title">Flow</Text>
              <div className="space-y-3 text-sm leading-6 text-slate-600">
                <div className="flex items-start gap-3">
                  <span className="mt-0.5 inline-flex h-6 w-6 items-center justify-center rounded-full bg-teal-700/10 font-semibold text-teal-800">1</span>
                  <span>Paste or edit matrix inputs in the active tab.</span>
                </div>
                <div className="flex items-start gap-3">
                  <span className="mt-0.5 inline-flex h-6 w-6 items-center justify-center rounded-full bg-teal-700/10 font-semibold text-teal-800">2</span>
                  <span>Trigger one compiled routine from the WASM bridge.</span>
                </div>
                <div className="flex items-start gap-3">
                  <span className="mt-0.5 inline-flex h-6 w-6 items-center justify-center rounded-full bg-teal-700/10 font-semibold text-teal-800">3</span>
                  <span>Inspect the structured result, matrix output, and raw JSON.</span>
                </div>
              </div>
            </div>
          </div>
        </div>
      </Header>

      <Content className="mx-auto w-[calc(100vw-16px)] max-w-[1360px] pb-8 pt-2 md:w-[min(1360px,calc(100vw-24px))]">
        <MetricStrip
          isRuntimeReady={isRuntimeReady}
          runtimeStatus={runtimeStatus}
          activeResultCount={activeResultCount}
        />

        <Card className="glass-card">
          <Tabs
            size="large"
            items={[
              {
                key: "gf2",
                label: (
                  <span>
                    <CalculatorOutlined />
                    GF(2)
                  </span>
                ),
                children: (
                  <Gf2Tab
                    isRuntimeReady={isRuntimeReady}
                    busyKey={busyKey}
                    matrixA={matrixA}
                    matrixB={matrixB}
                    matrixExponent={matrixExponent}
                    gf2Output={gf2Output}
                    setMatrixA={setMatrixA}
                    setMatrixB={setMatrixB}
                    setMatrixExponent={setMatrixExponent}
                    runAction={runAction}
                    copyResult={copyResult}
                  />
                ),
              },
              {
                key: "gf2m",
                label: (
                  <span>
                    <FunctionOutlined />
                    GF(2^m)
                  </span>
                ),
                children: (
                  <Gf2mTab
                    isRuntimeReady={isRuntimeReady}
                    busyKey={busyKey}
                    modulus={modulus}
                    element={element}
                    generatorPower={generatorPower}
                    gf2mMatrix={gf2mMatrix}
                    gf2mElementOutput={gf2mElementOutput}
                    gf2mMatrixOutput={gf2mMatrixOutput}
                    setModulus={setModulus}
                    setElement={setElement}
                    setGeneratorPower={setGeneratorPower}
                    setGf2mMatrix={setGf2mMatrix}
                    runAction={runAction}
                    copyResult={copyResult}
                  />
                ),
              },
              {
                key: "lowxor",
                label: (
                  <span>
                    <ThunderboltOutlined />
                    Low-Xor
                  </span>
                ),
                children: (
                  <LowXorTab
                    isRuntimeReady={isRuntimeReady}
                    busyKey={busyKey}
                    lowXorMatrix={lowXorMatrix}
                    lowXorOutput={lowXorOutput}
                    setLowXorMatrix={setLowXorMatrix}
                    runAction={runAction}
                    copyResult={copyResult}
                  />
                ),
              },
            ]}
          />
        </Card>
      </Content>
    </Layout>
  );
}

export default function App() {
  return (
    <ConfigProvider
      theme={{
        token: {
          colorPrimary: "#0f766e",
          colorInfo: "#0f766e",
          colorSuccess: "#13795b",
          colorWarning: "#c27c10",
          colorError: "#b42318",
          colorBgLayout: "#eef4f2",
          colorBgContainer: "rgba(255,255,255,0.86)",
          colorText: "#102a2b",
          colorTextSecondary: "#516062",
          borderRadius: 18,
          fontFamily:
            '"Avenir Next", "Segoe UI Variable", "PingFang SC", "Helvetica Neue", sans-serif',
          boxShadowTertiary: "0 20px 60px rgba(16, 42, 43, 0.10)",
        },
        components: {
          Card: {
            headerFontSize: 18,
          },
          Tabs: {
            itemSelectedColor: "#0f766e",
            itemHoverColor: "#0c5f59",
          },
          Button: {
            controlHeight: 42,
            fontWeight: 700,
          },
          Input: {
            controlHeight: 42,
          },
        },
      }}
    >
      <AntdApp>
        <MatrixToolsWorkbench />
      </AntdApp>
    </ConfigProvider>
  );
}
