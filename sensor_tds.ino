// Arquivo dedicado ao sensor de TDS (Sólidos Totais Dissolvidos)

// --- DEFINIÇÃO DA VARIÁVEL E VALOR INICIAL ---
// A variável do sensor agora é definida aqui.
float tds = 450.0;

// --- FUNÇÃO DE LEITURA/SIMULAÇÃO ---
void updateTds() {
  // Lógica de geração aleatória para TDS
  tds += random(-20, 21); // Variação de -20 a 20 ppm
  if (tds < 100 || tds > 1000) {
    tds = 450.0;
  }
  //
  // **FUTURAMENTE, SUBSTITUA O CÓDIGO ACIMA PELO CÓDIGO REAL DO SEU SENSOR**
  //
}