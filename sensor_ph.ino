// Arquivo dedicado ao sensor de pH

// --- DEFINIÇÃO DA VARIÁVEL E VALOR INICIAL ---
// A variável do sensor agora é definida aqui.
float ph = 7.2;

// --- FUNÇÃO DE LEITURA/SIMULAÇÃO ---
void updatePh() {
  // Lógica de geração aleatória para pH
  ph += random(-2, 3) / 100.0; // Variação de -0.02 a 0.02
  if (ph < 6 || ph > 9) {
    ph = 7.0;
  }
  //
  // **FUTURAMENTE, SUBSTITUA O CÓDIGO ACIMA PELO CÓDIGO REAL DO SEU SENSOR**
  //
}