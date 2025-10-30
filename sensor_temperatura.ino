// Arquivo dedicado ao sensor de Temperatura

// --- DEFINIÇÃO DA VARIÁVEL E VALOR INICIAL ---
// A variável do sensor agora é definida aqui. Esta é a única
// definição em todo o projeto.
float temperatura = 28.5;

// --- FUNÇÃO DE LEITURA/SIMULAÇÃO ---
void updateTemperature() {
  // Lógica de geração aleatória para temperatura
  temperatura += random(-5, 6) / 10.0; // Variação de -0.5 a 0.5
  if (temperatura < 20 || temperatura > 40) {
    temperatura = 30.0;
  }
  //
  // **FUTURAMENTE, SUBSTITUA O CÓDIGO ACIMA PELO CÓDIGO REAL DO SEU SENSOR**
  //
}