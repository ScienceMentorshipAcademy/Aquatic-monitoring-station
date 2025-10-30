// Arquivo dedicado ao sensor de Turbidez

// --- DEFINIÇÃO DA VARIÁVEL E VALOR INICIAL ---
// A variável do sensor agora é definida aqui.
float turbidez = 25.0;

// --- FUNÇÃO DE LEITURA/SIMULAÇÃO ---
void updateTurbidity() {
  // Lógica de geração aleatória para turbidez
  turbidez += random(-10, 11) / 10.0; // Variação de -1.0 a 1.0
  if (turbidez < 5 || turbidez > 100) {
    turbidez = 20.0;
  }
  //
  // **FUTURAMENTE, SUBSTITUA O CÓDIGO ACIMA PELO CÓDIGO REAL DO SEU SENSOR**
  //
}