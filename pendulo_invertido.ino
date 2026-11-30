#define TRIG 7
#define ECHO 6

#define ENA 10
#define IN1 8
#define IN2 9

const int VELOCIDADE = 255;
const int DIST_MIN = 5;    // cm: perto demais -> afastar
const int DIST_MAX = 23;   // cm: longe demais -> aproximar

float distancia;
long tempo;
bool indoPraFrente = true;   // estado inicial, definido UMA vez

void setup()
{
  Serial.begin(115200);

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);

  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
}

float lerDistancia()
{
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);

  tempo = pulseIn(ECHO, HIGH, 30000);  // ~5 m de alcance máximo
  if (tempo == 0)
    return -1;

  return tempo * 0.0343 / 2;
}

void motorFrente(int velocidade)
{
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  analogWrite(ENA, velocidade);
}

void motorReverso(int velocidade)
{
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  analogWrite(ENA, velocidade);
}

void parar()
{
  analogWrite(ENA, 0);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
}

void loop()
{
  distancia = lerDistancia();

  Serial.print("Distancia: ");
  Serial.println(distancia);

  if (distancia < 0)
  {
    parar();
    delay(50);
    return;
  }

  // Só troca de direção nos limites; no meio, mantém a direção atual
  if (distancia <= DIST_MIN)
  {
    indoPraFrente = false;
    Serial.println("AFASTANDO");
  }
  else if (distancia >= DIST_MAX)
  {
    indoPraFrente = true;
    Serial.println("APROXIMANDO");
  }
  else
  {
    Serial.println("MOVIMENTO");
  }

  if (indoPraFrente)
    motorFrente(VELOCIDADE);
  else
    motorReverso(VELOCIDADE);

  delay(60);   // leitura frequente; o motor continua girando entre leituras
}